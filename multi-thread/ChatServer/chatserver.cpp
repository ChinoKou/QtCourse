#include "chatserver.h"

#include <QMetaObject>
#include <QTcpSocket>
#include <QThread>

#include "chatprotocol.h"
#include "clientworker.h"

ChatServer::ChatServer(QObject* parent) : QTcpServer(parent), m_connSemaphore(ChatProtocol::MAX_CLIENTS) {}

ChatServer::~ChatServer() {
    stopServer();
}

bool ChatServer::startServer(const QHostAddress& address, quint16 port, QString* errorMessage) {
    if (isListening()) {
        stopServer();
    }
    if (!listen(address, port)) {
        if (errorMessage) {
            *errorMessage = errorString();
        }
        emit logMessage(QStringLiteral("ERR"), QStringLiteral("监听 %1:%2 失败: %3").arg(address.toString()).arg(port).arg(errorString()));
        return false;
    }
    emit logMessage(QStringLiteral("INFO"), QStringLiteral("服务端开始监听 %1:%2，最大并发信号量=%3").arg(address.toString()).arg(port).arg(ChatProtocol::MAX_CLIENTS));
    emitStats();
    return true;
}

void ChatServer::stopServer() {
    if (isListening()) {
        close();
        broadcastJson(ChatProtocol::makeSystemMessage(QStringLiteral("服务器即将停止运行")));
        emit logMessage(QStringLiteral("INFO"), QStringLiteral("服务端已停止监听"));
    }

    const QList<quint64> ids = m_sessions.keys();
    for (quint64 clientId : ids) {
        ManagedSession session = m_sessions.take(clientId);
        if (session.worker) {
            QMetaObject::invokeMethod(session.worker, "closeAndQuit", Qt::QueuedConnection);
        }
        else if (session.thread) {
            session.thread->quit();
        }
        if (session.thread) {
            session.thread->wait(2000);
        }
    }
    emit sessionsChanged();
    emitStats();
}

bool ChatServer::isRunning() const {
    return isListening();
}

QList<ClientSessionInfo> ChatServer::sessionsSnapshot() const {
    QList<ClientSessionInfo> result;
    result.reserve(m_sessions.size());
    for (const ManagedSession& session : m_sessions) {
        result.append(session.info);
    }
    return result;
}

void ChatServer::broadcastNotice(const QString& text) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    broadcastJson(ChatProtocol::makeSystemMessage(trimmed));
    emit logMessage(QStringLiteral("NOTICE"), QStringLiteral("广播系统通知: %1").arg(trimmed));
}

void ChatServer::incomingConnection(qintptr socketDescriptor) {
    if (!m_connSemaphore.tryAcquire()) {
        QTcpSocket tempSocket;
        if (tempSocket.setSocketDescriptor(socketDescriptor)) {
            tempSocket.abort();
        }
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("并发连接数已达上限 %1，已拒绝新连接").arg(ChatProtocol::MAX_CLIENTS));
        return;
    }

    const quint64 clientId = m_nextClientId++;
    auto* thread = new QThread(this);
    auto* worker = new ClientWorker(clientId, socketDescriptor);
    worker->moveToThread(thread);

    ManagedSession session;
    session.info.clientId = clientId;
    session.thread = thread;
    session.worker = worker;
    m_sessions.insert(clientId, session);

    connect(thread, &QThread::started, worker, &ClientWorker::start);
    connect(worker, &ClientWorker::connected, this, &ChatServer::onWorkerConnected);
    connect(worker, &ClientWorker::frameReceived, this, &ChatServer::onWorkerFrameReceived);
    connect(worker, &ClientWorker::disconnected, this, &ChatServer::onWorkerDisconnected);
    connect(worker, &ClientWorker::errorOccurred, this, &ChatServer::onWorkerError);
    connect(
        thread,
        &QThread::finished,
        this,
        [this]() { m_connSemaphore.release(); },
        Qt::DirectConnection);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);

    thread->start();
}

void ChatServer::onWorkerConnected(quint64 clientId, const QString& peerAddress, quint16 peerPort, const QString& threadTag) {
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end()) {
        return;
    }
    it->info.peerAddress = peerAddress;
    it->info.peerPort = peerPort;
    it->info.threadTag = threadTag;
    emit logMessage(QStringLiteral("NET"), QStringLiteral("客户端 #%1 (%2:%3) 已接入工作线程 %4")
                                              .arg(clientId)
                                              .arg(peerAddress)
                                              .arg(peerPort)
                                              .arg(threadTag));
    emit sessionsChanged();
    emitStats();
}

void ChatServer::onWorkerFrameReceived(quint64 clientId, const QByteArray& frame) {
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end()) {
        return;
    }
    it->info.rxCount += 1;

    QJsonObject obj;
    QString parseError;
    if (!ChatProtocol::decodeJson(frame, &obj, &parseError)) {
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("客户端 #%1 JSON 解析失败: %2").arg(clientId).arg(parseError));
        sendJsonToSession(clientId, ChatProtocol::makeErrorMessage(QStringLiteral("无效的 JSON 数据格式: %1").arg(parseError)));
        emit sessionsChanged();
        return;
    }

    handleJsonObject(clientId, obj);
    emit sessionsChanged();
}

void ChatServer::onWorkerDisconnected(quint64 clientId) {
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end()) {
        return;
    }
    const ClientSessionInfo info = it->info;
    const bool graceful = it->gracefulLogout;
    QThread* thread = it->thread;
    ClientWorker* worker = it->worker;
    m_sessions.erase(it);

    if (worker) {
        QMetaObject::invokeMethod(worker, "deleteLater", Qt::QueuedConnection);
    }
    if (thread) {
        thread->quit();
    }

    if (info.authenticated && !info.username.isEmpty()) {
        const QStringList users = authenticatedUsernames();
        broadcastJson(ChatProtocol::makeUserLeft(info.username, users));
        const QString reason = graceful ? QStringLiteral("主动退出") : QStringLiteral("异常断开连接");
        emit logMessage(graceful ? QStringLiteral("LEAVE") : QStringLiteral("WARN"),
                        QStringLiteral("用户 %1 (#%2) %3，当前在线 %4 人")
                            .arg(info.username)
                            .arg(info.clientId)
                            .arg(reason)
                            .arg(users.size()));
    }
    else {
        emit logMessage(QStringLiteral("NET"), QStringLiteral("未登录连接 #%1 (%2:%3) 已断开，释放线程 %4")
                                                  .arg(info.clientId)
                                                  .arg(info.peerAddress)
                                                  .arg(info.peerPort)
                                                  .arg(info.threadTag));
    }

    emit sessionsChanged();
    emitStats();
}

void ChatServer::onWorkerError(quint64 clientId, const QString& errorMessage) {
    emit logMessage(QStringLiteral("WARN"), QStringLiteral("客户端 #%1 套接字异常: %2").arg(clientId).arg(errorMessage));
}

void ChatServer::handleJsonObject(quint64 clientId, const QJsonObject& obj) {
    const QString type = obj.value(QStringLiteral("type")).toString();
    if (type == QStringLiteral("login")) {
        handleLoginRequest(clientId, obj);
    }
    else if (type == QStringLiteral("logout")) {
        handleLogoutRequest(clientId);
    }
    else if (type == QStringLiteral("chat")) {
        handleChatBroadcast(clientId, obj);
    }
    else {
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("客户端 #%1 发送未知消息类型: %2").arg(clientId).arg(type));
        sendJsonToSession(clientId, ChatProtocol::makeErrorMessage(QStringLiteral("不支持的消息类型: %1").arg(type)));
    }
}

void ChatServer::handleLogoutRequest(quint64 clientId) {
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end()) {
        return;
    }
    it->gracefulLogout = true;
    if (it->worker) {
        QMetaObject::invokeMethod(it->worker, "closeConnection", Qt::QueuedConnection);
    }
}

void ChatServer::handleLoginRequest(quint64 clientId, const QJsonObject& obj) {
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end()) {
        return;
    }

    const QString username = obj.value(QStringLiteral("username")).toString().trimmed();
    if (username.isEmpty() || username.size() > ChatProtocol::MAX_USERNAME_LEN) {
        sendJsonToSession(clientId, ChatProtocol::makeLoginResult(false, QString(), QStringList(), QStringLiteral("用户名长度必须为 1-%1 个字符").arg(ChatProtocol::MAX_USERNAME_LEN)));
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("客户端 #%1 登录失败: 用户名不合法").arg(clientId));
        return;
    }

    if (it->info.authenticated) {
        sendJsonToSession(clientId, ChatProtocol::makeLoginResult(true, it->info.username, authenticatedUsernames()));
        return;
    }

    const quint64 existingId = findSessionByUsername(username);
    if (existingId != 0) {
        sendJsonToSession(clientId, ChatProtocol::makeLoginResult(false, username, QStringList(), QStringLiteral("用户名 \"%1\" 已在线，请更换昵称").arg(username)));
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("客户端 #%1 登录被拒: 昵称 %2 重复").arg(clientId).arg(username));
        return;
    }

    it->info.authenticated = true;
    it->info.username = username;

    const QStringList users = authenticatedUsernames();
    sendJsonToSession(clientId, ChatProtocol::makeLoginResult(true, username, users));
    broadcastJson(ChatProtocol::makeUserJoined(username, users), clientId);
    emit logMessage(QStringLiteral("JOIN"), QStringLiteral("用户 %1 (#%2) 登录成功 [线程 %3]，在线 %4 人")
                                               .arg(username)
                                               .arg(clientId)
                                               .arg(it->info.threadTag)
                                               .arg(users.size()));
}

void ChatServer::handleChatBroadcast(quint64 clientId, const QJsonObject& obj) {
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end()) {
        return;
    }
    if (!it->info.authenticated) {
        sendJsonToSession(clientId, ChatProtocol::makeErrorMessage(QStringLiteral("未登录连接不允许发送聊天消息")));
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("未登录客户端 #%1 尝试发送消息被拦截").arg(clientId));
        return;
    }

    const QString text = obj.value(QStringLiteral("text")).toString().trimmed();
    if (text.isEmpty()) {
        sendJsonToSession(clientId, ChatProtocol::makeErrorMessage(QStringLiteral("消息内容不能为空")));
        return;
    }

    const QString sender = it->info.username;
    const QJsonObject outbound = ChatProtocol::makeChatBroadcast(sender, text);
    broadcastJson(outbound);
    emit logMessage(QStringLiteral("CHAT"), QStringLiteral("[广播] %1 -> 全体: %2").arg(sender, text));
}

QStringList ChatServer::authenticatedUsernames() const {
    QStringList names;
    for (const ManagedSession& session : m_sessions) {
        if (session.info.authenticated && !session.info.username.isEmpty()) {
            names.append(session.info.username);
        }
    }
    names.sort(Qt::CaseInsensitive);
    return names;
}

quint64 ChatServer::findSessionByUsername(const QString& username) const {
    for (const ManagedSession& session : m_sessions) {
        if (session.info.authenticated && session.info.username.compare(username, Qt::CaseInsensitive) == 0) {
            return session.info.clientId;
        }
    }
    return 0;
}

void ChatServer::sendJsonToSession(quint64 clientId, const QJsonObject& obj) {
    sendFrameToSession(clientId, ChatProtocol::encodeJson(obj));
}

void ChatServer::broadcastJson(const QJsonObject& obj, quint64 excludeClientId) {
    const QByteArray encoded = ChatProtocol::encodeJson(obj);
    const QList<quint64> ids = m_sessions.keys();
    for (quint64 id : ids) {
        if (id == excludeClientId) {
            continue;
        }
        const auto it = m_sessions.constFind(id);
        if (it != m_sessions.constEnd() && it->info.authenticated) {
            sendFrameToSession(id, encoded);
        }
    }
}

void ChatServer::sendFrameToSession(quint64 clientId, const QByteArray& frame) {
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end() || !it->worker) {
        return;
    }
    it->info.txCount += 1;
    QMetaObject::invokeMethod(it->worker, "sendFrame", Qt::QueuedConnection, Q_ARG(QByteArray, frame));
}

void ChatServer::emitStats() {
    emit threadStatsChanged(m_sessions.size(), m_poolTaskCount);
}
