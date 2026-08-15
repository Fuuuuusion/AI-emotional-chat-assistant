#include "ChatClient.h"

#include <QAbstractSocket>
#include <QTcpSocket>

ChatClient::ChatClient(QObject* parent)
    : QObject(parent), socket_(new QTcpSocket(this))
{
    connect(socket_, &QTcpSocket::connected, this, &ChatClient::onConnected);
    connect(socket_, &QTcpSocket::readyRead, this, &ChatClient::onReadyRead);
    connect(socket_, &QTcpSocket::disconnected,
            this, &ChatClient::onDisconnected);
    connect(socket_, &QTcpSocket::errorOccurred,
            this, &ChatClient::onError);
}

ChatClient::~ChatClient() = default;

void ChatClient::connectTo(const QString& host, quint16 port)
{
    if (socket_->state() != QAbstractSocket::UnconnectedState)
        socket_->abort();
    codec_.clear();
    socket_->connectToHost(host, port);
}

void ChatClient::disconnectFrom()
{
    socket_->disconnectFromHost();
}

bool ChatClient::isConnected() const
{
    return socket_->state() == QAbstractSocket::ConnectedState;
}

void ChatClient::send(const ChatMessage& msg)
{
    if (isConnected())
        socket_->write(msg.toFrame());
}

void ChatClient::onConnected()
{
    emit connected();
}

void ChatClient::onReadyRead()
{
    const QVector<QByteArray> frames =
        codec_.feed(socket_->readAll());
    for (const QByteArray& frame : frames)
        emit messageReceived(ChatMessage::fromJson(frame));
}

void ChatClient::onError(QAbstractSocket::SocketError)
{
    emit connectionError(socket_->errorString());
}

void ChatClient::onDisconnected()
{
    emit disconnected();
}
