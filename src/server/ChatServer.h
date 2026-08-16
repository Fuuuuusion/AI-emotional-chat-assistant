#pragma once

#include <QHash>
#include <QObject>

#include "common/Protocol.h"

class AiProxy;
class QTcpServer;
class QTcpSocket;
struct ServerConfig;

// 聊天服务器：连接管理 + 消息路由 + AI 代理
class ChatServer : public QObject
{
    Q_OBJECT
public:
    explicit ChatServer(const ServerConfig& cfg, QObject* parent = nullptr);
    ~ChatServer() override;

    bool start(QString* error);
    quint16 port() const;

signals:
    void logMessage(const QString& line);

private slots:
    void onNewConnection();
    void onReadyRead();
    void onDisconnected();

    void onAiChunk(const QString& nick, const QString& msgId,
                   const QString& delta);
    void onAiDone(const QString& nick, const QString& msgId,
                  const QString& full);
    void onAiError(const QString& nick, const QString& msgId,
                   const QString& message);
    void onAnalyzeResult(const QString& nick, const QString& msgId,
                         const QVariantMap& result);

private:
    struct Conn
    {
        QTcpSocket* socket = nullptr;
        QString nick;
        QVariantMap avatar; // {kind: builtin|image, index|data}
        QString dhPublic;    // 端到端加密 DH 公钥（十进制字符串，私钥永不出客户端）
        FrameCodec codec;
    };

    Conn* connForSocket(QTcpSocket* socket) const;
    QVariantList avatarList() const;
    void handleMessage(Conn* c, const ChatMessage& msg);
    void send(Conn* c, const ChatMessage& msg);
    void sendTo(const QString& nick, const ChatMessage& msg);
    void broadcast(const ChatMessage& msg, const QString& exceptNick = {});
    void broadcastUsers();

    static ChatMessage makeReply(const QString& type, const QString& text);

    QTcpServer* tcp_ = nullptr;
    QHash<QTcpSocket*, Conn*> sockets_;
    QHash<QString, Conn*> byNick_;
    AiProxy* ai_ = nullptr;
    quint16 port_ = 8899;
};
