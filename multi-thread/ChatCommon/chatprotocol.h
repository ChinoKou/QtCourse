#ifndef CHATPROTOCOL_H
#define CHATPROTOCOL_H

#include <QByteArray>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace ChatProtocol {

inline constexpr quint16 DEFAULT_PORT = 8888;
inline constexpr int MAX_FRAME_BYTES = 1024 * 1024;
inline constexpr int MAX_CLIENTS = 64;
inline constexpr int THREAD_POOL_LIMIT = 8;
inline constexpr int CONNECT_TIMEOUT_MS = 5000;
inline constexpr int MAX_USERNAME_LEN = 32;

inline QString revealSecret(const char* encoded) {
    QByteArray raw = QByteArray::fromBase64(encoded);
    const QByteArray key("multi-thread");
    for (int i = 0; i < raw.size(); ++i) {
        raw[i] = static_cast<char>(raw.at(i) ^ key.at(i % key.size()));
    }
    return QString::fromUtf8(raw);
}

inline QString currentTimeText() {
    return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
}

inline QByteArray encodeJson(const QJsonObject& obj) {
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

inline bool decodeJson(const QByteArray& raw, QJsonObject* outObj, QString* errorMessage = nullptr) {
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (errorMessage) {
            *errorMessage = parseError.errorString();
        }
        return false;
    }
    if (!doc.isObject()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("JSON 根节点必须是对象");
        }
        return false;
    }
    if (outObj) {
        *outObj = doc.object();
    }
    return true;
}

inline QJsonArray toJsonArray(const QStringList& items) {
    QJsonArray arr;
    for (const QString& item : items) {
        arr.append(item);
    }
    return arr;
}

inline QStringList fromJsonArray(const QJsonArray& arr) {
    QStringList list;
    list.reserve(arr.size());
    for (const QJsonValue& val : arr) {
        if (val.isString()) {
            list.append(val.toString());
        }
    }
    return list;
}

inline QJsonObject makeLoginRequest(const QString& username) {
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("login"));
    obj.insert(QStringLiteral("username"), username);
    return obj;
}

inline QJsonObject makeLogoutRequest(const QString& username) {
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("logout"));
    obj.insert(QStringLiteral("username"), username);
    return obj;
}

inline QJsonObject makeLoginResult(bool ok, const QString& username, const QStringList& users, const QString& error = QString()) {
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("login_result"));
    obj.insert(QStringLiteral("ok"), ok);
    obj.insert(QStringLiteral("username"), username);
    obj.insert(QStringLiteral("users"), toJsonArray(users));
    if (!error.isEmpty()) {
        obj.insert(QStringLiteral("error"), error);
    }
    return obj;
}

inline QJsonObject makeChatBroadcast(const QString& sender, const QString& text, const QString& timestamp = currentTimeText()) {
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("chat"));
    obj.insert(QStringLiteral("sender"), sender);
    obj.insert(QStringLiteral("text"), text);
    obj.insert(QStringLiteral("timestamp"), timestamp);
    return obj;
}

inline QJsonObject makePrivateChat(const QString& sender, const QString& target, const QString& text, const QString& timestamp = currentTimeText()) {
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("private_chat"));
    obj.insert(QStringLiteral("sender"), sender);
    obj.insert(QStringLiteral("target"), target);
    obj.insert(QStringLiteral("text"), text);
    obj.insert(QStringLiteral("timestamp"), timestamp);
    return obj;
}

inline QJsonObject makeUserJoined(const QString& username, const QStringList& users, const QString& timestamp = currentTimeText()) {
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("user_joined"));
    obj.insert(QStringLiteral("username"), username);
    obj.insert(QStringLiteral("users"), toJsonArray(users));
    obj.insert(QStringLiteral("timestamp"), timestamp);
    return obj;
}

inline QJsonObject makeUserLeft(const QString& username, const QStringList& users, const QString& timestamp = currentTimeText()) {
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("user_left"));
    obj.insert(QStringLiteral("username"), username);
    obj.insert(QStringLiteral("users"), toJsonArray(users));
    obj.insert(QStringLiteral("timestamp"), timestamp);
    return obj;
}

inline QJsonObject makeSystemMessage(const QString& text, const QString& timestamp = currentTimeText()) {
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("system"));
    obj.insert(QStringLiteral("text"), text);
    obj.insert(QStringLiteral("timestamp"), timestamp);
    return obj;
}

inline QJsonObject makeErrorMessage(const QString& message) {
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("error"));
    obj.insert(QStringLiteral("message"), message);
    obj.insert(QStringLiteral("timestamp"), currentTimeText());
    return obj;
}

}  // namespace ChatProtocol

#endif
