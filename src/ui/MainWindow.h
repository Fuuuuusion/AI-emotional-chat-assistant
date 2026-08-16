#pragma once

#include <QMainWindow>

#include "client/ChatClient.h"
#include "common/CryptoUtil.h"
#include "common/Protocol.h"

class ChatWindow;
class ConnectPage;
class QStackedWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onConnectRequested(const QString& host, quint16 port,
                            const QString& nick, const QVariantMap& avatar);
    void onClientConnected();
    void onMessage(const ChatMessage& msg);
    void onClientError(const QString& message);
    void onClientDisconnected();

private:
    void setupStyle();

    ChatClient client_;
    QStackedWidget* stack_ = nullptr;
    ConnectPage* connectPage_ = nullptr;
    ChatWindow* chatWindow_ = nullptr;
    QString nick_;
    QVariantMap pendingAvatar_;
    quint64 dhPrivate_ = 0;
    quint64 dhPublic_ = 0;
};
