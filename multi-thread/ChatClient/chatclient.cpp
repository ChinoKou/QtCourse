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

void ChatClient::connectToServer(const QString& host, quint16 port) {
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_userRequestedDisconnect = true;
        m_socket->abort();
    }
    m_userRequestedDisconnect = false;
    m_buffer.clear();
    m_connectTimer->start(ChatProtocol::CONNECT_TIMEOUT_MS);
    m_socket->connectToHost(host, port);
}

void ChatClient::disconnectFromServer() {
    m_connectTimer->stop();
    m_userRequestedDisconnect = true;
    m_buffer.clear();
    if (m_socket->state() == QAbstractSocket::UnconnectedState) {
        return;
    }
    m_socket->disconnectFromHost();
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->abort();
    }
}

bool ChatClient::isConnected() const {
    return m_socket->state() == QAbstractSocket::ConnectedState;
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

void ChatClient::onSocketConnected() {
    m_connectTimer->stop();
    emit connected();
}

void ChatClient::onSocketDisconnected() {
    m_connectTimer->stop();
    m_buffer.clear();
    const bool expected = m_userRequestedDisconnect;
    m_userRequestedDisconnect = false;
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
        if (!line.isEmpty()) {
            emit frameReceived(line);
        }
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
