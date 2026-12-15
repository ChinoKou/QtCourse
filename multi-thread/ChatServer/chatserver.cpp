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
    return [this]() {
        QList<ClientSessionInfo> result;
        result.reserve(m_sessions.size());
        for (const ManagedSession& session : m_sessions) {
            result.append(session.info);
        }
        return result;
    }();
}

void ChatServer::broadcastNotice(const QString& text) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    const QByteArray raw = QStringLiteral("[系统通知] %1").arg(trimmed).toUtf8();
    broadcastRawFrame(raw);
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
    connect(thread, &QThread::finished, this, [this]() {
        m_connSemaphore.release();
    });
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
    const QString text = QString::fromUtf8(frame);
    emit logMessage(QStringLiteral("NET"), QStringLiteral("收到客户端 #%1 [%2] 数据: %3")
                                              .arg(clientId)
                                              .arg(it->info.threadTag, text));
    const QByteArray reply = QStringLiteral("[客户端#%1] %2").arg(clientId).arg(text).toUtf8();
    broadcastRawFrame(reply);
    emit sessionsChanged();
}

void ChatServer::onWorkerDisconnected(quint64 clientId) {
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end()) {
        return;
    }
    const ClientSessionInfo info = it->info;
    QThread* thread = it->thread;
    ClientWorker* worker = it->worker;
    m_sessions.erase(it);

    if (worker) {
        QMetaObject::invokeMethod(worker, "deleteLater", Qt::QueuedConnection);
    }
    if (thread) {
        thread->quit();
    }

    emit logMessage(QStringLiteral("NET"), QStringLiteral("客户端 #%1 (%2:%3) 已断开，释放线程 %4")
                                              .arg(info.clientId)
                                              .arg(info.peerAddress)
                                              .arg(info.peerPort)
                                              .arg(info.threadTag));
    emit sessionsChanged();
    emitStats();
}

void ChatServer::onWorkerError(quint64 clientId, const QString& errorMessage) {
    emit logMessage(QStringLiteral("WARN"), QStringLiteral("客户端 #%1 套接字异常: %2").arg(clientId).arg(errorMessage));
}

void ChatServer::sendFrameToSession(quint64 clientId, const QByteArray& frame) {
    auto it = m_sessions.find(clientId);
    if (it == m_sessions.end() || !it->worker) {
        return;
    }
    it->info.txCount += 1;
    QMetaObject::invokeMethod(it->worker, "sendFrame", Qt::QueuedConnection, Q_ARG(QByteArray, frame));
}

void ChatServer::broadcastRawFrame(const QByteArray& frame) {
    const QList<quint64> ids = m_sessions.keys();
    for (quint64 id : ids) {
        sendFrameToSession(id, frame);
    }
}

void ChatServer::emitStats() {
    emit threadStatsChanged(m_sessions.size(), m_poolTaskCount);
}
