#include "ChatServer.h"

#include "AiProxy.h"
#include "common/Config.h"

#include <QDateTime>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>

ChatServer::ChatServer(const ServerConfig& cfg, QObject* parent)
    : QObject(parent), port_(cfg.port)
{
    ai_ = new AiProxy(cfg, this);
    connect(ai_, &AiProxy::chunk, this, &ChatServer::onAiChunk);
    connect(ai_, &AiProxy::done, this, &ChatServer::onAiDone);
    connect(ai_, &AiProxy::error, this, &ChatServer::onAiError);
    connect(ai_, &AiProxy::analyzeResult, this, &ChatServer::onAnalyzeResult);
}

ChatServer::~ChatServer()
{
    qDeleteAll(sockets_);
}

bool ChatServer::start(QString* error)
{
    tcp_ = new QTcpServer(this);
    connect(tcp_, &QTcpServer::newConnection,
            this, &ChatServer::onNewConnection);
    if (!tcp_->listen(QHostAddress::Any, port_)) {
        if (error)
            *error = tcp_->errorString();
        return false;
    }
    port_ = tcp_->serverPort();
    emit logMessage(QStringLiteral("服务器已启动，监听端口 %1，AI 后端：%2")
                        .arg(port_)
                        .arg(ai_->provider()));
    if (!ai_->enabled()) {
        emit logMessage(QStringLiteral(
            "警告：AI 未配置 api_key，客户端请求 AI 时会收到错误提示"));
    }
    return true;
}

quint16 ChatServer::port() const
{
    return port_;
}

ChatServer::Conn* ChatServer::connForSocket(QTcpSocket* socket) const
{
    return sockets_.value(socket, nullptr);
}

QVariantList ChatServer::avatarList() const
{
    QVariantList list;
    for (auto it = byNick_.constBegin(); it != byNick_.constEnd(); ++it) {
        QVariantMap entry;
        entry[QStringLiteral("nick")] = it.key();
        entry[QStringLiteral("avatar")] = it.value()->avatar;
        entry[QStringLiteral("dhPublic")] = it.value()->dhPublic;
        list.append(entry);
    }
    return list;
}

void ChatServer::onNewConnection()
{
    while (QTcpSocket* socket = tcp_->nextPendingConnection()) {
        auto* c = new Conn;
        c->socket = socket;
        sockets_.insert(socket, c);
        connect(socket, &QTcpSocket::readyRead,
                this, &ChatServer::onReadyRead);
        connect(socket, &QTcpSocket::disconnected,
                this, &ChatServer::onDisconnected);
        emit logMessage(QStringLiteral("新连接：%1")
                            .arg(socket->peerAddress().toString()));
    }
}

void ChatServer::onReadyRead()
{
    auto* socket = qobject_cast<QTcpSocket*>(sender());
    Conn* c = connForSocket(socket);
    if (!c)
        return;

    const QVector<QByteArray> frames =
        c->codec.feed(socket->readAll());
    for (const QByteArray& frame : frames)
        handleMessage(c, ChatMessage::fromJson(frame));
}

void ChatServer::onDisconnected()
{
    auto* socket = qobject_cast<QTcpSocket*>(sender());
    Conn* c = connForSocket(socket);
    if (!c)
        return;
    sockets_.remove(socket);
    if (!c->nick.isEmpty()) {
        byNick_.remove(c->nick);
        ChatMessage m;
        m.type = QStringLiteral("user_left");
        m.from = c->nick;
        broadcast(m);
        broadcastUsers();
        emit logMessage(QStringLiteral("用户离线：%1").arg(c->nick));
    }
    socket->deleteLater();
    delete c;
}

ChatMessage ChatServer::makeReply(const QString& type, const QString& text)
{
    ChatMessage m;
    m.type = type;
    m.from = QStringLiteral("server");
    m.ts = QDateTime::currentDateTime().toString(Qt::ISODate);
    m.text = text;
    return m;
}

void ChatServer::handleMessage(Conn* c, const ChatMessage& msg)
{
    if (msg.type == QStringLiteral("login")) {
        const QString nick = msg.from.trimmed();
        if (nick.isEmpty() || nick.size() > 16 || nick == QLatin1String("*")) {
            send(c, makeReply(QStringLiteral("error"),
                              QStringLiteral("昵称不合法（1-16 个字符）")));
            return;
        }
        if (byNick_.contains(nick)) {
            send(c, makeReply(QStringLiteral("error"),
                              QStringLiteral("昵称已被占用：%1").arg(nick)));
            return;
        }
        if (!c->nick.isEmpty()) {
            send(c, makeReply(QStringLiteral("error"),
                              QStringLiteral("重复登录")));
            return;
        }

        c->nick = nick;
        c->avatar = msg.payload.value(QStringLiteral("avatar")).toMap();
        c->dhPublic =
            msg.payload.value(QStringLiteral("dhPublic")).toString();
        byNick_.insert(nick, c);

        ChatMessage ok = makeReply(QStringLiteral("login_ok"), QString());
        ok.payload[QStringLiteral("users")] =
            QStringList(byNick_.keys());
        ok.payload[QStringLiteral("avatars")] = avatarList();
        send(c, ok);

        ChatMessage joined;
        joined.type = QStringLiteral("user_joined");
        joined.from = nick;
        joined.payload[QStringLiteral("avatar")] = c->avatar;
        joined.payload[QStringLiteral("dhPublic")] = c->dhPublic;
        broadcast(joined, nick);
        broadcastUsers();
        emit logMessage(QStringLiteral("用户上线：%1（在线 %2 人）")
                            .arg(nick)
                            .arg(byNick_.size()));
        return;
    }

    if (c->nick.isEmpty()) {
        send(c, makeReply(QStringLiteral("error"),
                          QStringLiteral("请先登录")));
        return;
    }

    if (msg.type == QStringLiteral("chat")) {
        ChatMessage relay = msg;
        relay.from = c->nick;
        const QString to = msg.to.trimmed();
        if (to.isEmpty() || to == QLatin1String("*")) {
            broadcast(relay, c->nick);
        } else if (byNick_.contains(to)) {
            send(byNick_.value(to), relay);
        } else {
            send(c, makeReply(QStringLiteral("error"),
                              QStringLiteral("用户不在线：%1").arg(to)));
        }
        return;
    }

    if (msg.type == QStringLiteral("typing")) {
        ChatMessage relay = msg;
        relay.from = c->nick;
        if (byNick_.contains(msg.to))
            send(byNick_.value(msg.to), relay);
        return;
    }

    if (msg.type == QStringLiteral("ai_chat")) {
        if (!ai_->enabled()) {
            send(c, makeReply(
                         QStringLiteral("error"),
                         QStringLiteral(
                             "AI 服务未配置：请在 config.ini 填写 api_key，"
                             "或把 provider 设为 demo")));
            return;
        }
        const QVariantList messages =
            msg.payload.value(QStringLiteral("messages")).toList();
        if (messages.isEmpty()) {
            send(c, makeReply(QStringLiteral("error"),
                              QStringLiteral("AI 请求的消息列表为空")));
            return;
        }
        ai_->chatAsync(c->nick, msg.msgId, messages);
        return;
    }

    if (msg.type == QStringLiteral("ai_analyze_req")) {
        if (!ai_->enabled())
            return; // 静默跳过，客户端走默认中性
        ai_->analyzeAsync(c->nick, msg.msgId, msg.text);
        return;
    }

    send(c, makeReply(QStringLiteral("error"),
                      QStringLiteral("未知消息类型：%1").arg(msg.type)));
}

void ChatServer::send(Conn* c, const ChatMessage& msg)
{
    if (!c || !c->socket || !c->socket->isValid())
        return;
    if (c && c->socket && c->socket->isValid())
        c->socket->write(msg.toFrame());
}

void ChatServer::sendTo(const QString& nick, const ChatMessage& msg)
{
    Conn* c = byNick_.value(nick, nullptr);
    if (c)
        send(c, msg);
}

void ChatServer::broadcast(const ChatMessage& msg, const QString& exceptNick)
{
    for (Conn* c : std::as_const(byNick_)) {
        if (c->nick != exceptNick)
            send(c, msg);
    }
}

void ChatServer::broadcastUsers()
{
    ChatMessage m = makeReply(QStringLiteral("users"), QString());
    m.payload[QStringLiteral("users")] = QStringList(byNick_.keys());
    m.payload[QStringLiteral("avatars")] = avatarList();
    broadcast(m);
}

void ChatServer::onAiChunk(const QString& nick, const QString& msgId,
                           const QString& delta)
{
    Conn* c = byNick_.value(nick, nullptr);
    if (!c)
        return;
    ChatMessage m;
    m.type = QStringLiteral("ai_chunk");
    m.from = QStringLiteral("server");
    m.msgId = msgId;
    m.text = delta;
    send(c, m);
}

void ChatServer::onAiDone(const QString& nick, const QString& msgId,
                          const QString& full)
{
    Conn* c = byNick_.value(nick, nullptr);
    if (!c)
        return;
    ChatMessage m;
    m.type = QStringLiteral("ai_done");
    m.from = QStringLiteral("server");
    m.msgId = msgId;
    m.text = full;
    send(c, m);
}

void ChatServer::onAiError(const QString& nick, const QString& msgId,
                           const QString& message)
{
    Conn* c = byNick_.value(nick, nullptr);
    if (!c)
        return;
    ChatMessage m;
    m.type = QStringLiteral("ai_error");
    m.from = QStringLiteral("server");
    m.msgId = msgId;
    m.text = message;
    send(c, m);
}

void ChatServer::onAnalyzeResult(const QString& nick, const QString& msgId,
                                 const QVariantMap& result)
{
    Conn* c = byNick_.value(nick, nullptr);
    if (!c)
        return;
    ChatMessage m;
    m.type = QStringLiteral("ai_analyze");
    m.from = QStringLiteral("server");
    m.msgId = msgId;
    m.payload = result;
    send(c, m);
}
