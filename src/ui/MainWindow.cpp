#include "MainWindow.h"

#include "database/HistoryService.h"
#include "ui/ChatWindow.h"
#include "ui/ConnectPage.h"

#include <QApplication>
#include <QCoreApplication>
#include <QStackedWidget>

namespace {

// 把服务器下发的 [{nick, avatar, dhPublic}, ...] 转成 nick -> 用户信息的映射
QVariantMap userInfoFromList(const QVariantList& list)
{
    QVariantMap map;
    for (const QVariant& v : list) {
        const QVariantMap entry = v.toMap();
        map.insert(entry.value(QStringLiteral("nick")).toString(),
                   entry);
    }
    return map;
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setupStyle();

    HistoryService::setDbPath(
        QCoreApplication::applicationDirPath() +
        QStringLiteral("/chat_history.db"));

    stack_ = new QStackedWidget(this);
    setCentralWidget(stack_);

    connectPage_ = new ConnectPage(this);
    chatWindow_ = new ChatWindow(this);
    chatWindow_->init(&client_);
    stack_->addWidget(connectPage_);
    stack_->addWidget(chatWindow_);
    stack_->setCurrentWidget(connectPage_);

    connect(connectPage_, &ConnectPage::connectRequested,
            this, &MainWindow::onConnectRequested);
    connect(&client_, &ChatClient::connected,
            this, &MainWindow::onClientConnected);
    connect(&client_, &ChatClient::messageReceived,
            this, &MainWindow::onMessage);
    connect(&client_, &ChatClient::connectionError,
            this, &MainWindow::onClientError);
    connect(&client_, &ChatClient::disconnected,
            this, &MainWindow::onClientDisconnected);

    setWindowTitle(QStringLiteral("AI 智能聊天助手"));
    resize(1080, 720);
}

void MainWindow::setupStyle()
{
    qApp->setStyleSheet(QStringLiteral(R"(
        QMainWindow, QStackedWidget { background: #f5f6f8; }

        #connectCard {
            background: #ffffff;
            border-radius: 16px;
            border: 1px solid #e3e6ee;
        }
        #connectTitle {
            font-size: 24px;
            font-weight: bold;
            color: #2c3e50;
        }
        #connectSubtitle { font-size: 12px; color: #9aa3b2; }
        #connectInput {
            background: #f5f6f8;
            border: 1px solid #dde1e9;
            border-radius: 8px;
            padding: 8px 10px;
            font-size: 14px;
        }
        #connectInput:focus { border-color: #6a86d6; }
        #connectButton {
            background: #4f74d0;
            color: white;
            border: none;
            border-radius: 8px;
            padding: 10px 0;
            font-size: 15px;
        }
        #connectButton:hover { background: #4164bd; }

        #contactList {
            background: #fafbfd;
            border-right: 1px solid #e6e9f0;
            font-size: 14px;
            outline: none;
        }
        #contactList::item {
            padding: 12px 16px;
            border-bottom: 1px solid #f0f2f6;
            color: #333;
        }
        #contactList::item:selected {
            background: #e8eefc;
            color: #33549e;
        }
        #selfPanel {
            background: #f0f2f7;
            border-top: 1px solid #e0e4ec;
        }
        #selfName {
            font-size: 14px;
            font-weight: bold;
            color: #333333;
        }

        #chatStatus {
            background: #ffffff;
            border-bottom: 1px solid #e6e9f0;
            color: #666;
            font-size: 13px;
        }
        #msgScroll { background: #eef0f4; }
        #msgScroll QWidget#qt_scrollarea_viewport { background: #eef0f4; }

        QFrame#bubbleSelf {
            background: #95ec69;
            border-radius: 10px;
        }
        QFrame#bubblePeer {
            background: #ffffff;
            border: 1px solid #e0e4ec;
            border-radius: 10px;
        }
        QFrame#bubbleAi {
            background: #eef3ff;
            border: 1px solid #dbe5fb;
            border-radius: 10px;
        }

        #chatInput {
            background: #ffffff;
            border: 1px solid #dde1e9;
            border-radius: 10px;
            padding: 9px 12px;
            font-size: 14px;
        }
        #chatInput:focus { border-color: #6a86d6; }
        #sendButton {
            background: #4f74d0;
            color: white;
            border: none;
            border-radius: 10px;
            padding: 9px 22px;
            font-size: 14px;
        }
        #sendButton:hover { background: #4164bd; }
    )"));
}

void MainWindow::onConnectRequested(const QString& host, quint16 port,
                                    const QString& nick,
                                    const QVariantMap& avatar)
{
    if (host.isEmpty() || nick.isEmpty()) {
        connectPage_->setStatus(QStringLiteral("请填写服务器地址和昵称"), true);
        return;
    }
    nick_ = nick;
    connectPage_->setStatus(
        QStringLiteral("正在连接 %1:%2 …").arg(host).arg(port));
    pendingAvatar_ = avatar;
    dhPrivate_ = CryptoUtil::generatePrivateKey();
    dhPublic_ = CryptoUtil::dhPublic(dhPrivate_);
    client_.connectTo(host, port);
}

void MainWindow::onClientConnected()
{
    ChatMessage m;
    m.type = QStringLiteral("login");
    m.from = nick_;
    m.payload[QStringLiteral("avatar")] = pendingAvatar_;
    m.payload[QStringLiteral("dhPublic")] = QString::number(dhPublic_);
    client_.send(m);
}

void MainWindow::onMessage(const ChatMessage& msg)
{
    if (msg.type == QStringLiteral("login_ok")) {
        const QVariantMap userInfo = userInfoFromList(
            msg.payload.value(QStringLiteral("avatars")).toList());
        chatWindow_->onLoginOk(
            nick_,
            msg.payload.value(QStringLiteral("users")).toStringList(),
            userInfo,
            dhPrivate_);
        setWindowTitle(QStringLiteral("AI 智能聊天助手 - %1").arg(nick_));
        stack_->setCurrentWidget(chatWindow_);
        return;
    }
    if (msg.type == QStringLiteral("users")) {
        chatWindow_->updateUsers(
            msg.payload.value(QStringLiteral("users")).toStringList(),
            userInfoFromList(
                msg.payload.value(QStringLiteral("avatars")).toList()));
        return;
    }
    if (msg.type == QStringLiteral("user_joined")) {
        chatWindow_->onUserJoined(
            msg.from,
            QVariantMap{
                {QStringLiteral("avatar"),
                 msg.payload.value(QStringLiteral("avatar"))},
                {QStringLiteral("dhPublic"),
                 msg.payload.value(QStringLiteral("dhPublic"))}});
        return;
    }
    if (msg.type == QStringLiteral("user_left")) {
        chatWindow_->onUserLeft(msg.from);
        return;
    }
    if (msg.type == QStringLiteral("error")) {
        chatWindow_->showServerError(msg.text);
        return;
    }
    chatWindow_->onMessage(msg);
}

void MainWindow::onClientError(const QString& message)
{
    connectPage_->setStatus(QStringLiteral("连接失败：%1").arg(message), true);
    stack_->setCurrentWidget(connectPage_);
}

void MainWindow::onClientDisconnected()
{
    connectPage_->setStatus(QStringLiteral("连接已断开"), true);
    stack_->setCurrentWidget(connectPage_);
    chatWindow_->reset();
}
