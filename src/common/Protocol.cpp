#include "Protocol.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QtEndian>

#include <cstring>

QJsonObject ChatMessage::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("type")] = type;
    o[QStringLiteral("from")] = from;
    o[QStringLiteral("to")] = to;
    o[QStringLiteral("msgId")] = msgId;
    o[QStringLiteral("ts")] = ts;
    o[QStringLiteral("text")] = text;
    o[QStringLiteral("payload")] = QJsonObject::fromVariantMap(payload);
    return o;
}

ChatMessage ChatMessage::fromJson(const QByteArray& data)
{
    ChatMessage m;
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isObject())
        return m;
    const QJsonObject o = doc.object();
    m.type = o.value(QStringLiteral("type")).toString();
    m.from = o.value(QStringLiteral("from")).toString();
    m.to = o.value(QStringLiteral("to")).toString();
    m.msgId = o.value(QStringLiteral("msgId")).toString();
    m.ts = o.value(QStringLiteral("ts")).toString();
    m.text = o.value(QStringLiteral("text")).toString();
    m.payload = o.value(QStringLiteral("payload")).toObject().toVariantMap();
    return m;
}

QByteArray ChatMessage::toFrame() const
{
    const QByteArray json =
        QJsonDocument(toJson()).toJson(QJsonDocument::Compact);
    return FrameCodec::wrap(json);
}

QByteArray FrameCodec::wrap(const QByteArray& json)
{
    QByteArray frame;
    const quint32 len = static_cast<quint32>(json.size());
    frame.resize(static_cast<int>(len) + 4);
    qToBigEndian<quint32>(len, reinterpret_cast<uchar*>(frame.data()));
    std::memcpy(frame.data() + 4, json.constData(),
                static_cast<size_t>(json.size()));
    return frame;
}

QVector<QByteArray> FrameCodec::feed(const QByteArray& data)
{
    QVector<QByteArray> frames;
    buf_.append(data);

    constexpr quint32 kMaxFrame = 4 * 1024 * 1024; // 单帧上限 4MB
    while (buf_.size() >= 4) {
        const quint32 len = qFromBigEndian<quint32>(
            reinterpret_cast<const uchar*>(buf_.constData()));
        if (len > kMaxFrame) {
            // 恶意/损坏数据：丢弃整个缓冲，防止内存膨胀
            buf_.clear();
            break;
        }
        if (buf_.size() < static_cast<int>(len) + 4)
            break;
        frames.append(buf_.mid(4, static_cast<int>(len)));
        buf_.remove(0, static_cast<int>(len) + 4);
    }
    return frames;
}

void FrameCodec::clear()
{
    buf_.clear();
}
