#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <QHash>
#include <QHostAddress>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QSemaphore>
#include <QStringList>
#include <QTcpServer>
#include <QThreadPool>

#include "messagetask.h"

class ClientWorker;
class QThread;

struct ClientSessionInfo {
    quint64 clientId = 0;
    QString username;
    QString peerAddress;
    quint16 peerPort = 0;
    QString threadTag;
    bool authenticated = false;
    int rxCount = 0;
    int txCount = 0;
};

class ChatServer : public QTcpServer {
    Q_OBJECT

public:
    explicit ChatServer(QObject* parent = nullptr);
    ~ChatServer() override;

    bool startServer(const QHostAddress& address, quint16 port, QString* errorMessage = nullptr);
    void stopServer();
    bool isRunning() const;
    QList<ClientSessionInfo> sessionsSnapshot() const;
    int poolMaxThreads() const;
    int poolActiveThreads() const;

    void broadcastNotice(const QString& text);

signals:
    void logMessage(const QString& level, const QString& message);
    void sessionsChanged();
    void threadStatsChanged(int activeWorkers, int poolTasks);

protected:
    void incomingConnection(qintptr socketDescriptor) override;

private slots:
    void onWorkerConnected(quint64 clientId, const QString& peerAddress, quint16 peerPort, const QString& threadTag);
    void onWorkerFrameReceived(quint64 clientId, const QByteArray& frame);
    void onWorkerDisconnected(quint64 clientId);
    void onWorkerError(quint64 clientId, const QString& errorMessage);
    void onTaskPrepared(const PreparedTaskResult& result);

private:
    struct ManagedSession {
        ClientSessionInfo info;
        QThread* thread = nullptr;
        ClientWorker* worker = nullptr;
        bool gracefulLogout = false;
    };

    void processPreparedResult(const PreparedTaskResult& item);
    void handleLoginRequest(const PreparedTaskResult& item);
    void handleLogoutRequest(quint64 clientId);
    void handleChatBroadcast(const PreparedTaskResult& item);
    void handlePrivateChat(const PreparedTaskResult& item);
    QStringList authenticatedUsernames() const;
    quint64 findSessionByUsername(const QString& username) const;
    void sendJsonToSession(quint64 clientId, const QJsonObject& obj);
    void broadcastJson(const QJsonObject& obj, quint64 excludeClientId = 0);
    void sendFrameToSession(quint64 clientId, const QByteArray& frame);
    void emitStats();

    QHash<quint64, ManagedSession> m_sessions;
    QSemaphore m_connSemaphore;
    QSemaphore m_taskSemaphore;
    QThreadPool m_threadPool;
    QMap<quint64, PreparedTaskResult> m_pendingResults;
    quint64 m_nextClientId = 1;
    quint64 m_nextAssignSeq = 1;
    quint64 m_nextCommitSeq = 1;
    int m_poolTaskCount = 0;
};

#endif
