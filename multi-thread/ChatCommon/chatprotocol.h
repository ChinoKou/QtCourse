#ifndef CHATPROTOCOL_H
#define CHATPROTOCOL_H

#include <QByteArray>
#include <QString>
#include <QtGlobal>

namespace ChatProtocol {

inline constexpr quint16 DEFAULT_PORT = 8888;
inline constexpr int MAX_FRAME_BYTES = 1024 * 1024;
inline constexpr int MAX_CLIENTS = 64;
inline constexpr int THREAD_POOL_LIMIT = 8;
inline constexpr int CONNECT_TIMEOUT_MS = 5000;

inline QString revealSecret(const char* encoded) {
    QByteArray raw = QByteArray::fromBase64(encoded);
    const QByteArray key("multi-thread");
    for (int i = 0; i < raw.size(); ++i) {
        raw[i] = static_cast<char>(raw.at(i) ^ key.at(i % key.size()));
    }
    return QString::fromUtf8(raw);
}

}

#endif
