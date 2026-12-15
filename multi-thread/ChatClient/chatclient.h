#ifndef CHATCLIENT_H
#define CHATCLIENT_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QtGlobal>

class QTcpSocket;
class QTimer;

class ChatClient : public QObject {
    Q_OBJECT

public:
    explicit ChatClient(QObject* parent = nullptr);

    void connectToServer(const QString& host, quint16 port);
    void disconnectFromServer();
    bool isConnected() const;
    bool sendFrame(const QByteArray& frame);

signals:
    void connected();
    void disconnected(bool expected);
    void frameReceived(const QByteArray& frame);
    void connectionError(const QString& errorMessage);

private slots:
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketReadyRead();
    void onSocketError();
    void onConnectTimeout();

private:
    QTcpSocket* m_socket = nullptr;
    QTimer* m_connectTimer = nullptr;
    QByteArray m_buffer;
    bool m_userRequestedDisconnect = false;
};

#endif
