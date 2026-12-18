#include "chatserver.h"

#include <QMetaObject>
#include <QTcpSocket>
#include <QThread>

#include "chatprotocol.h"
#include "clientworker.h"

ChatServer::ChatServer(QObject* parent)
    : QTcpServer(parent),
      m_connSemaphore(ChatProtocol::MAX_CLIENTS),
      m_taskSemaphore(ChatProtocol::THREAD_POOL_LIMIT * 4) {
    qRegisterMetaType<PreparedTaskResult>("PreparedTaskResult");
    m_threadPool.setMaxThreadCount(ChatProtocol::THREAD_POOL_LIMIT);
}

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
    emit logMessage(QStringLiteral("INFO"),
                    QStringLiteral("服务端开始监听 %1:%2，连接信号量=%3，线程池上限=%4")
                        .arg(address.toString())
                        .arg(port)
                        .arg(ChatProtocol::MAX_CLIENTS)
                        .arg(m_threadPool.maxThreadCount()));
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
    m_threadPool.clear();
    m_threadPool.waitForDone();
    m_pendingResults.clear();
    m_nextAssignSeq = 1;
    m_nextCommitSeq = 1;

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

int ChatServer::poolMaxThreads() const {
    return m_threadPool.maxThreadCount();
}

int ChatServer::poolActiveThreads() const {
    return m_threadPool.activeThreadCount();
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

    if (!m_taskSemaphore.tryAcquire(1, 500)) {
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("线程池任务队列信号量已满，拒绝客户端 #%1 报文").arg(clientId));
        sendJsonToSession(clientId, ChatProtocol::makeErrorMessage(QStringLiteral("服务器任务队列繁忙，请稍后重试")));
        return;
    }

    const quint64 seq = m_nextAssignSeq++;
    auto* task = new MessageDispatchTask(seq, clientId, frame, this, &m_taskSemaphore);
    m_threadPool.start(task);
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

void ChatServer::onTaskPrepared(const PreparedTaskResult& result) {
    m_pendingResults.insert(result.seq, result);
    while (m_pendingResults.contains(m_nextCommitSeq)) {
        const PreparedTaskResult item = m_pendingResults.take(m_nextCommitSeq);
        m_nextCommitSeq += 1;
        m_poolTaskCount += 1;
        processPreparedResult(item);
    }
    emit sessionsChanged();
    emitStats();
}

void ChatServer::processPreparedResult(const PreparedTaskResult& item) {
    if (!m_sessions.contains(item.clientId)) {
        return;
    }

    if (!item.validJson) {
        emit logMessage(QStringLiteral("WARN"),
                        QStringLiteral("[池线程 %1] 客户端 #%2 JSON 解析失败: %3")
                            .arg(item.poolThreadTag)
                            .arg(item.clientId)
                            .arg(item.parseError));
        sendJsonToSession(item.clientId, ChatProtocol::makeErrorMessage(QStringLiteral("无效的 JSON 数据格式: %1").arg(item.parseError)));
        return;
    }

    if (item.type == QStringLiteral("login")) {
        handleLoginRequest(item);
    }
    else if (item.type == QStringLiteral("logout")) {
        handleLogoutRequest(item.clientId);
    }
    else if (item.type == QStringLiteral("chat")) {
        handleChatBroadcast(item);
    }
    else if (item.type == QStringLiteral("private_chat")) {
        handlePrivateChat(item);
    }
    else {
        emit logMessage(QStringLiteral("WARN"),
                        QStringLiteral("[池线程 %1] 客户端 #%2 发送未知消息类型: %3")
                            .arg(item.poolThreadTag)
                            .arg(item.clientId)
                            .arg(item.type));
        sendJsonToSession(item.clientId, ChatProtocol::makeErrorMessage(QStringLiteral("不支持的消息类型: %1").arg(item.type)));
    }
}

void ChatServer::handleLoginRequest(const PreparedTaskResult& item) {
    auto it = m_sessions.find(item.clientId);
    if (it == m_sessions.end()) {
        return;
    }

    const QString username = item.username;
    if (username.isEmpty() || username.size() > ChatProtocol::MAX_USERNAME_LEN) {
        sendJsonToSession(item.clientId, ChatProtocol::makeLoginResult(false, QString(), QStringList(), QStringLiteral("用户名长度必须为 1-%1 个字符").arg(ChatProtocol::MAX_USERNAME_LEN)));
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("[池线程 %1] 客户端 #%2 登录失败: 用户名不合法").arg(item.poolThreadTag).arg(item.clientId));
        return;
    }

    if (it->info.authenticated) {
        sendJsonToSession(item.clientId, ChatProtocol::makeLoginResult(true, it->info.username, authenticatedUsernames()));
        return;
    }

    const quint64 existingId = findSessionByUsername(username);
    if (existingId != 0) {
        sendJsonToSession(item.clientId, ChatProtocol::makeLoginResult(false, username, QStringList(), QStringLiteral("用户名 \"%1\" 已在线，请更换昵称").arg(username)));
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("[池线程 %1] 客户端 #%2 登录被拒: 昵称 %3 重复").arg(item.poolThreadTag).arg(item.clientId).arg(username));
        return;
    }

    it->info.authenticated = true;
    it->info.username = username;

    const QStringList users = authenticatedUsernames();
    sendJsonToSession(item.clientId, ChatProtocol::makeLoginResult(true, username, users));
    broadcastJson(ChatProtocol::makeUserJoined(username, users), item.clientId);
    emit logMessage(QStringLiteral("JOIN"),
                    QStringLiteral("[池线程 %1] 用户 %2 (#%3) 登录成功 [Socket线程 %4]，在线 %5 人")
                        .arg(item.poolThreadTag, username)
                        .arg(item.clientId)
                        .arg(it->info.threadTag)
                        .arg(users.size()));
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

void ChatServer::handleChatBroadcast(const PreparedTaskResult& item) {
    auto it = m_sessions.find(item.clientId);
    if (it == m_sessions.end()) {
        return;
    }
    if (!it->info.authenticated) {
        sendJsonToSession(item.clientId, ChatProtocol::makeErrorMessage(QStringLiteral("未登录连接不允许发送聊天消息")));
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("未登录客户端 #%1 尝试发送消息被拦截").arg(item.clientId));
        return;
    }

    if (item.text.isEmpty()) {
        sendJsonToSession(item.clientId, ChatProtocol::makeErrorMessage(QStringLiteral("消息内容不能为空")));
        return;
    }

    const QString sender = it->info.username;
    broadcastJson(ChatProtocol::makeChatBroadcast(sender, item.text));
    emit logMessage(QStringLiteral("CHAT"), QStringLiteral("[池线程 %1] [广播] %2 -> 全体: %3").arg(item.poolThreadTag, sender, item.text));
}

void ChatServer::handlePrivateChat(const PreparedTaskResult& item) {
    auto it = m_sessions.find(item.clientId);
    if (it == m_sessions.end()) {
        return;
    }
    if (!it->info.authenticated) {
        sendJsonToSession(item.clientId, ChatProtocol::makeErrorMessage(QStringLiteral("未登录连接不允许发送私聊消息")));
        return;
    }
    if (item.text.isEmpty()) {
        sendJsonToSession(item.clientId, ChatProtocol::makeErrorMessage(QStringLiteral("私聊消息内容不能为空")));
        return;
    }

    const QString sender = it->info.username;
    if (item.target.isEmpty() || item.target.compare(sender, Qt::CaseInsensitive) == 0) {
        sendJsonToSession(item.clientId, ChatProtocol::makeErrorMessage(QStringLiteral("请选择其他在线用户作为私聊对象")));
        return;
    }

    const quint64 targetId = findSessionByUsername(item.target);
    if (targetId == 0) {
        sendJsonToSession(item.clientId, ChatProtocol::makeErrorMessage(QStringLiteral("用户 \"%1\" 不在线或已离开").arg(item.target)));
        emit logMessage(QStringLiteral("WARN"), QStringLiteral("[池线程 %1] [私聊失败] %2 -> %3 (目标不在线)").arg(item.poolThreadTag, sender, item.target));
        return;
    }

    const QString canonicalTarget = m_sessions.value(targetId).info.username;
    const QJsonObject payload = ChatProtocol::makePrivateChat(sender, canonicalTarget, item.text);
    sendJsonToSession(item.clientId, payload);
    sendJsonToSession(targetId, payload);
    emit logMessage(QStringLiteral("PRIVATE"), QStringLiteral("[池线程 %1] [私聊] %2 -> %3: %4").arg(item.poolThreadTag, sender, canonicalTarget, item.text));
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
