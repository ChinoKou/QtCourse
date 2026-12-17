#ifndef MESSAGETASK_H
#define MESSAGETASK_H

#include <QByteArray>
#include <QJsonObject>
#include <QMetaType>
#include <QRunnable>
#include <QString>
#include <QtGlobal>

class ChatServer;
class QSemaphore;

struct PreparedTaskResult {
    quint64 seq = 0;
    quint64 clientId = 0;
    bool validJson = false;
    QString parseError;
    QString type;
    QString username;
    QString target;
    QString text;
    QString poolThreadTag;
};

Q_DECLARE_METATYPE(PreparedTaskResult)

class MessageDispatchTask : public QRunnable {
public:
    MessageDispatchTask(quint64 seq,
                        quint64 clientId,
                        QByteArray rawFrame,
                        ChatServer* server,
                        QSemaphore* taskSemaphore);
    void run() override;

private:
    quint64 m_seq = 0;
    quint64 m_clientId = 0;
    QByteArray m_rawFrame;
    ChatServer* m_server = nullptr;
    QSemaphore* m_taskSemaphore = nullptr;
};

#endif
