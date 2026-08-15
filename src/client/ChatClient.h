#pragma once

#include <QAbstractSocket>
#include <QObject>

#include "common/Protocol.h"

class QTcpSocket;

// 客户端网络封装：连接服务器、收发 JSON 帧
class ChatClient : public QObject
{
    Q_OBJECT
public:
    explicit ChatClient(QObject* parent = nullptr);
    ~ChatClient() override;

    void connectTo(const QString& host, quint16 port);
    void disconnectFrom();
    bool isConnected() const;
    void send(const ChatMessage& msg);

signals:
    void connected();
    void disconnected();
    void connectionError(const QString& message);
    void messageReceived(const ChatMessage& msg);

private slots:
    void onConnected();
    void onReadyRead();
    void onError(QAbstractSocket::SocketError socketError);
    void onDisconnected();

private:
    QTcpSocket* socket_ = nullptr;
    FrameCodec codec_;
};
