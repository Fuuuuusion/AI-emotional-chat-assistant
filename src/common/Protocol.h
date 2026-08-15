#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QVariant>
#include <QVector>

// 一条聊天消息（JSON 载体，帧内容）
struct ChatMessage
{
    QString type;    // login / chat / ai_chat / ai_chunk / ai_done / ...
    QString from;    // 发送方昵称（服务器系统消息用 "server"）
    QString to;      // 接收方昵称；"*" 表示广播
    QString msgId;   // 消息唯一 ID（UUID）
    QString ts;      // ISO 时间戳
    QString text;    // 文本内容（或 ai_chunk 的增量）
    QVariantMap payload; // 附加字段（users/messages/sentiment 等）

    QJsonObject toJson() const;
    static ChatMessage fromJson(const QByteArray& data);

    // 直接编码成网络帧（4 字节大端长度 + JSON）
    QByteArray toFrame() const;
};

// 帧编解码器：TCP 是字节流，需要自己分帧
// 帧格式：[4 字节大端长度][UTF-8 JSON]
class FrameCodec
{
public:
    // 喂入新数据，返回解析出的完整帧（JSON 字节，不含长度头）
    QVector<QByteArray> feed(const QByteArray& data);

    static QByteArray wrap(const QByteArray& json);
    void clear();

private:
    QByteArray buf_;
};
