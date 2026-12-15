#ifndef CLIENTWORKER_H
#define CLIENTWORKER_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QtGlobal>

class QTcpSocket;

class ClientWorker : public QObject {
    Q_OBJECT

public:
    explicit ClientWorker(quint64 clientId, qintptr socketDescriptor, QObject* parent = nullptr);

public slots:
    void start();
    void sendFrame(const QByteArray& frame);
    void closeConnection();
    void closeAndQuit();

signals:
    void connected(quint64 clientId, const QString& peerAddress, quint16 peerPort, const QString& threadTag);
    void frameReceived(quint64 clientId, const QByteArray& frame);
    void disconnected(quint64 clientId);
    void errorOccurred(quint64 clientId, const QString& errorMessage);

private slots:
    void onReadyRead();
    void onSocketDisconnected();
    void onSocketError();

private:
    void emitDisconnectedOnce();

    quint64 m_clientId = 0;
    qintptr m_socketDescriptor = -1;
    QTcpSocket* m_socket = nullptr;
    QByteArray m_buffer;
    bool m_disconnectedEmitted = false;
};

#endif
