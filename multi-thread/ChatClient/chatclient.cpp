#include "chatclient.h"

#include <QAbstractSocket>
#include <QTcpSocket>
#include <QTimer>

#include "chatprotocol.h"

ChatClient::ChatClient(QObject* parent)
    : QObject(parent), m_socket(new QTcpSocket(this)), m_connectTimer(new QTimer(this)) {
    m_connectTimer->setSingleShot(true);
    connect(m_connectTimer, &QTimer::timeout, this, &ChatClient::onConnectTimeout);
    connect(m_socket, &QTcpSocket::connected, this, &ChatClient::onSocketConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &ChatClient::onSocketDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ChatClient::onSocketReadyRead);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &ChatClient::onSocketError);
}

void ChatClient::connectToServer(const QString& host, quint16 port, const QString& username) {
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_userRequestedDisconnect = true;
        m_socket->abort();
    }
    m_userRequestedDisconnect = false;
    m_authenticated = false;
    m_pendingUsername = username.trimmed();
    m_username.clear();
    m_buffer.clear();
    m_connectTimer->start(ChatProtocol::CONNECT_TIMEOUT_MS);
    m_socket->connectToHost(host, port);
}

void ChatClient::disconnectFromServer() {
    m_connectTimer->stop();
    const bool wasAuthenticated = m_authenticated && isConnected();
    const QString currentUser = m_username;
    m_userRequestedDisconnect = true;
    m_authenticated = false;
    m_buffer.clear();
    if (m_socket->state() == QAbstractSocket::UnconnectedState) {
        return;
    }
    if (wasAuthenticated && !currentUser.isEmpty()) {
        sendFrame(ChatProtocol::encodeJson(ChatProtocol::makeLogoutRequest(currentUser)));
    }
    m_socket->disconnectFromHost();
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->waitForDisconnected(300);
        if (m_socket->state() != QAbstractSocket::UnconnectedState) {
            m_socket->abort();
        }
    }
}

bool ChatClient::isConnected() const {
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

bool ChatClient::sendJson(const QJsonObject& obj) {
    return sendFrame(ChatProtocol::encodeJson(obj));
}

bool ChatClient::sendBroadcastChat(const QString& text) {
    if (!m_authenticated) {
        return false;
    }
    return sendJson(ChatProtocol::makeChatBroadcast(m_username, text));
}

bool ChatClient::sendPrivateChat(const QString& target, const QString& text) {
    if (!m_authenticated) {
        return false;
    }
    return sendJson(ChatProtocol::makePrivateChat(m_username, target, text));
}

QString ChatClient::username() const {
    return m_username;
}

void ChatClient::onSocketConnected() {
    m_connectTimer->stop();
    sendJson(ChatProtocol::makeLoginRequest(m_pendingUsername));
}

void ChatClient::onSocketDisconnected() {
    m_connectTimer->stop();
    m_buffer.clear();
    const bool expected = m_userRequestedDisconnect;
    m_userRequestedDisconnect = false;
    m_authenticated = false;
    emit disconnected(expected);
}

void ChatClient::onSocketReadyRead() {
    m_buffer.append(m_socket->readAll());
    if (m_buffer.size() > ChatProtocol::MAX_FRAME_BYTES) {
        m_buffer.clear();
        m_socket->abort();
        emit connectionError(QStringLiteral("接收到超长数据帧，已主动断开"));
        return;
    }

    while (true) {
        const int newlineIdx = m_buffer.indexOf('\n');
        if (newlineIdx < 0) {
            break;
        }
        QByteArray line = m_buffer.left(newlineIdx).trimmed();
        m_buffer.remove(0, newlineIdx + 1);
        if (line.isEmpty()) {
            continue;
        }
        QJsonObject obj;
        QString parseError;
        if (!ChatProtocol::decodeJson(line, &obj, &parseError)) {
            emit serverErrorReceived(QStringLiteral("协议解析失败: %1").arg(parseError));
            continue;
        }
        handleJsonObject(obj);
    }
}

void ChatClient::onSocketError() {
    m_connectTimer->stop();
    if (m_userRequestedDisconnect) {
        return;
    }
    emit connectionError(m_socket->errorString());
}

void ChatClient::onConnectTimeout() {
    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        m_userRequestedDisconnect = false;
        m_socket->abort();
        emit connectionError(QStringLiteral("连接服务器超时"));
    }
}

void ChatClient::handleJsonObject(const QJsonObject& obj) {
    const QString type = obj.value(QStringLiteral("type")).toString();
    if (type == QStringLiteral("login_result")) {
        const bool ok = obj.value(QStringLiteral("ok")).toBool();
        if (ok) {
            m_authenticated = true;
            m_username = obj.value(QStringLiteral("username")).toString();
            const QStringList users = ChatProtocol::fromJsonArray(obj.value(QStringLiteral("users")).toArray());
            emit loginSucceeded(m_username, users);
        }
        else {
            const QString err = obj.value(QStringLiteral("error")).toString(QStringLiteral("登录失败"));
            disconnectFromServer();
            emit loginFailed(err);
        }
        return;
    }

    if (type == QStringLiteral("chat")) {
        emit chatReceived(obj.value(QStringLiteral("sender")).toString(),
                          obj.value(QStringLiteral("text")).toString(),
                          obj.value(QStringLiteral("timestamp")).toString());
    }
    else if (type == QStringLiteral("private_chat")) {
        emit privateChatReceived(obj.value(QStringLiteral("sender")).toString(),
                                 obj.value(QStringLiteral("target")).toString(),
                                 obj.value(QStringLiteral("text")).toString(),
                                 obj.value(QStringLiteral("timestamp")).toString());
    }
    else if (type == QStringLiteral("user_joined")) {
        emit userJoined(obj.value(QStringLiteral("username")).toString(),
                        ChatProtocol::fromJsonArray(obj.value(QStringLiteral("users")).toArray()),
                        obj.value(QStringLiteral("timestamp")).toString());
    }
    else if (type == QStringLiteral("user_left")) {
        emit userLeft(obj.value(QStringLiteral("username")).toString(),
                      ChatProtocol::fromJsonArray(obj.value(QStringLiteral("users")).toArray()),
                      obj.value(QStringLiteral("timestamp")).toString());
    }
    else if (type == QStringLiteral("system")) {
        emit systemReceived(obj.value(QStringLiteral("text")).toString(),
                            obj.value(QStringLiteral("timestamp")).toString());
    }
    else if (type == QStringLiteral("error")) {
        emit serverErrorReceived(obj.value(QStringLiteral("message")).toString());
    }
}

bool ChatClient::sendFrame(const QByteArray& frame) {
    if (!isConnected()) {
        return false;
    }
    QByteArray payload = frame;
    if (!payload.endsWith('\n')) {
        payload.append('\n');
    }
    const qint64 written = m_socket->write(payload);
    m_socket->flush();
    return written >= 0;
}
