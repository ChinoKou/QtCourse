#include "clientworker.h"

#include <QAbstractSocket>
#include <QHostAddress>
#include <QTcpSocket>
#include <QThread>

#include "chatprotocol.h"

ClientWorker::ClientWorker(quint64 clientId, qintptr socketDescriptor, QObject* parent)
    : QObject(parent), m_clientId(clientId), m_socketDescriptor(socketDescriptor) {}

void ClientWorker::start() {
    m_socket = new QTcpSocket(this);
    if (!m_socket->setSocketDescriptor(m_socketDescriptor)) {
        emit errorOccurred(m_clientId, m_socket->errorString());
        emitDisconnectedOnce();
        return;
    }

    connect(m_socket, &QTcpSocket::readyRead, this, &ClientWorker::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientWorker::onSocketDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &ClientWorker::onSocketError);

    const QString threadTag = QStringLiteral("0x%1").arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);
    emit connected(m_clientId, m_socket->peerAddress().toString(), m_socket->peerPort(), threadTag);
}

void ClientWorker::sendFrame(const QByteArray& frame) {
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState) {
        return;
    }
    QByteArray payload = frame;
    if (!payload.endsWith('\n')) {
        payload.append('\n');
    }
    m_socket->write(payload);
    m_socket->flush();
}

void ClientWorker::closeConnection() {
    if (!m_socket) {
        emitDisconnectedOnce();
        return;
    }
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->disconnectFromHost();
        if (m_socket->state() != QAbstractSocket::UnconnectedState) {
            m_socket->abort();
        }
    }
    else {
        emitDisconnectedOnce();
    }
}

void ClientWorker::closeAndQuit() {
    closeConnection();
    deleteLater();
    QThread::currentThread()->quit();
}

void ClientWorker::onReadyRead() {
    if (!m_socket) {
        return;
    }
    m_buffer.append(m_socket->readAll());
    if (m_buffer.size() > ChatProtocol::MAX_FRAME_BYTES) {
        emit errorOccurred(m_clientId, QStringLiteral("单帧数据超过最大允许字节限制"));
        m_buffer.clear();
        m_socket->abort();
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
            emit frameReceived(m_clientId, line);
        }
    }
}

void ClientWorker::onSocketDisconnected() {
    emitDisconnectedOnce();
}

void ClientWorker::onSocketError() {
    if (!m_socket) {
        return;
    }
    if (m_socket->error() != QAbstractSocket::RemoteHostClosedError) {
        emit errorOccurred(m_clientId, m_socket->errorString());
    }
}

void ClientWorker::emitDisconnectedOnce() {
    if (m_disconnectedEmitted) {
        return;
    }
    m_disconnectedEmitted = true;
    emit disconnected(m_clientId);
}
