#include "messagetask.h"

#include <QMetaObject>
#include <QSemaphore>
#include <QThread>

#include "chatprotocol.h"
#include "chatserver.h"

MessageDispatchTask::MessageDispatchTask(quint64 seq,
                                         quint64 clientId,
                                         QByteArray rawFrame,
                                         ChatServer* server,
                                         QSemaphore* taskSemaphore)
    : m_seq(seq),
      m_clientId(clientId),
      m_rawFrame(std::move(rawFrame)),
      m_server(server),
      m_taskSemaphore(taskSemaphore) {
    setAutoDelete(true);
}

void MessageDispatchTask::run() {
    PreparedTaskResult result;
    result.seq = m_seq;
    result.clientId = m_clientId;
    result.poolThreadTag = QStringLiteral("0x%1").arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);

    QJsonObject obj;
    QString parseError;
    if (!ChatProtocol::decodeJson(m_rawFrame, &obj, &parseError)) {
        result.validJson = false;
        result.parseError = parseError;
    }
    else {
        result.validJson = true;
        result.type = obj.value(QStringLiteral("type")).toString();
        result.username = obj.value(QStringLiteral("username")).toString().trimmed();
        result.target = obj.value(QStringLiteral("target")).toString().trimmed();
        result.text = obj.value(QStringLiteral("text")).toString().trimmed();
    }

    if (m_server) {
        QMetaObject::invokeMethod(m_server, "onTaskPrepared", Qt::QueuedConnection, Q_ARG(PreparedTaskResult, result));
    }
    if (m_taskSemaphore) {
        m_taskSemaphore->release();
    }
}
