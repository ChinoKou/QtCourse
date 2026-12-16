#ifndef CHATCLIENT_H
#define CHATCLIENT_H

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtGlobal>

class QTcpSocket;
class QTimer;

class ChatClient : public QObject {
    Q_OBJECT

public:
    explicit ChatClient(QObject* parent = nullptr);

    void connectToServer(const QString& host, quint16 port, const QString& username);
    void disconnectFromServer();
    bool isConnected() const;
    bool sendJson(const QJsonObject& obj);
    bool sendBroadcastChat(const QString& text);
    bool sendPrivateChat(const QString& target, const QString& text);
    QString username() const;

signals:
    void loginSucceeded(const QString& username, const QStringList& users);
    void loginFailed(const QString& errorMessage);
    void disconnected(bool expected);
    void chatReceived(const QString& sender, const QString& text, const QString& timestamp);
    void privateChatReceived(const QString& sender, const QString& target, const QString& text, const QString& timestamp);
    void userJoined(const QString& username, const QStringList& users, const QString& timestamp);
    void userLeft(const QString& username, const QStringList& users, const QString& timestamp);
    void systemReceived(const QString& text, const QString& timestamp);
    void serverErrorReceived(const QString& message);
    void connectionError(const QString& errorMessage);

private slots:
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketReadyRead();
    void onSocketError();
    void onConnectTimeout();

private:
    void handleJsonObject(const QJsonObject& obj);
    bool sendFrame(const QByteArray& frame);

    QTcpSocket* m_socket = nullptr;
    QTimer* m_connectTimer = nullptr;
    QByteArray m_buffer;
    QString m_pendingUsername;
    QString m_username;
    bool m_userRequestedDisconnect = false;
    bool m_authenticated = false;
};

#endif
