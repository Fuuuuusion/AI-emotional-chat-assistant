#include "ChatWindow.h"

#include "client/ChatClient.h"
#include "common/CryptoUtil.h"
#include "database/HistoryService.h"
#include "ui/AvatarUtil.h"
#include "ui/SidePanel.h"
#include "ui/SuggestionBar.h"

#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QUuid>
#include <QVBoxLayout>

namespace {
constexpr int kAiContactRole = Qt::UserRole;
}

ChatWindow::ChatWindow(QWidget* parent)
    : QWidget(parent)
{
    buildUi();
    streamTimer_.setInterval(25);
    connect(&streamTimer_, &QTimer::timeout,
            this, &ChatWindow::onStreamTick);
}

void ChatWindow::init(ChatClient* client)
{
    client_ = client;
}

void ChatWindow::buildUi()
{
    auto* outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // 左：会话列表
    contactList_ = new QListWidget(this);
    contactList_->setObjectName(QStringLiteral("contactList"));
    contactList_->setFixedWidth(180);
    connect(contactList_, &QListWidget::currentTextChanged,
            this, &ChatWindow::switchContact);

    auto* leftPanel = new QWidget(this);
    auto* leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(0);
    leftLayout->addWidget(contactList_, 1);

    // 左下角：当前登录用户（头像 + 用户名）
    selfPanel_ = new QWidget(leftPanel);
    selfPanel_->setObjectName(QStringLiteral("selfPanel"));
    selfPanel_->setFixedWidth(180);
    auto* selfLayout = new QHBoxLayout(selfPanel_);
    selfLayout->setContentsMargins(12, 8, 12, 8);
    selfLayout->setSpacing(10);
    selfAvatar_ = new QLabel(selfPanel_);
    selfAvatar_->setFixedSize(40, 40);
    selfName_ = new QLabel(selfPanel_);
    selfName_->setObjectName(QStringLiteral("selfName"));
    selfLayout->addWidget(selfAvatar_);
    selfLayout->addWidget(selfName_);
    selfLayout->addStretch(1);
    leftLayout->addWidget(selfPanel_);
    outer->addWidget(leftPanel);

    // 右：聊天区 + 侧边栏
    auto* right = new QSplitter(Qt::Horizontal, this);

    auto* chatArea = new QWidget(right);
    auto* chatLayout = new QVBoxLayout(chatArea);
    chatLayout->setContentsMargins(0, 0, 0, 0);
    chatLayout->setSpacing(0);

    statusLabel_ = new QLabel(QStringLiteral("聊天助手"), chatArea);
    statusLabel_->setObjectName(QStringLiteral("chatStatus"));
    statusLabel_->setContentsMargins(16, 10, 16, 10);
    chatLayout->addWidget(statusLabel_);

    scrollArea_ = new QScrollArea(chatArea);
    scrollArea_->setObjectName(QStringLiteral("msgScroll"));
    scrollArea_->setWidgetResizable(true);
    scrollArea_->setFrameShape(QFrame::NoFrame);
    msgContainer_ = new QWidget;
    msgLayout_ = new QVBoxLayout(msgContainer_);
    msgLayout_->setContentsMargins(8, 8, 8, 8);
    msgLayout_->setSpacing(2);
    msgLayout_->addStretch(1);
    scrollArea_->setWidget(msgContainer_);
    chatLayout->addWidget(scrollArea_, 1);

    suggestionBar_ = new SuggestionBar(chatArea);
    suggestionBar_->setContentsMargins(12, 4, 12, 0);
    connect(suggestionBar_, &SuggestionBar::suggestionClicked,
            this, &ChatWindow::onSuggestionClicked);
    chatLayout->addWidget(suggestionBar_);

    auto* inputRow = new QHBoxLayout;
    inputRow->setContentsMargins(12, 8, 12, 12);
    inputRow->setSpacing(8);
    input_ = new QLineEdit(chatArea);
    input_->setPlaceholderText(
        QStringLiteral("输入消息，Enter 发送（选择 AI 助手即可对话）"));
    input_->setObjectName(QStringLiteral("chatInput"));
    connect(input_, &QLineEdit::returnPressed, this, &ChatWindow::sendCurrent);
    sendButton_ = new QPushButton(QStringLiteral("发送"), chatArea);
    sendButton_->setObjectName(QStringLiteral("sendButton"));
    sendButton_->setCursor(Qt::PointingHandCursor);
    connect(sendButton_, &QPushButton::clicked, this, &ChatWindow::sendCurrent);
    inputRow->addWidget(input_, 1);
    inputRow->addWidget(sendButton_);
    chatLayout->addLayout(inputRow);

    right->addWidget(chatArea);
    sidePanel_ = new SidePanel(right);
    sidePanel_->setVisible(true);
    right->addWidget(sidePanel_);
    right->setStretchFactor(0, 1);
    right->setStretchFactor(1, 0);
    right->setSizes({720, 240});

    outer->addWidget(right, 1);
}

void ChatWindow::onLoginOk(const QString& nick, const QStringList& users,
                           const QVariantMap& userInfo, quint64 dhPrivate)
{
    myNick_ = nick;
    users_ = users;
    userInfo_ = userInfo;
    dhPrivate_ = dhPrivate;
    rebuildDhMap();
    aiSessionLoaded_ = false;
    reset();

    contactList_->blockSignals(true);
    contactList_->clear();
    contactList_->blockSignals(false);
    addContact(QStringLiteral("AI 助手"));
    for (const QString& u : std::as_const(users_)) {
        if (u != myNick_)
            addContact(u); // 不显示自己，避免和自己聊天
    }

    statusLabel_->setText(
        QStringLiteral("已连接服务器，在线 %1 人").arg(users_.size()));
    refreshSelfPanel();
    contactList_->setCurrentRow(0);
    switchContact(QStringLiteral("AI 助手"));
}

void ChatWindow::updateUsers(const QStringList& users,
                             const QVariantMap& userInfo)
{
    users_ = users;
    userInfo_ = userInfo;
    rebuildDhMap();
    const QString current = currentContact_;
    contactList_->blockSignals(true);
    contactList_->clear();
    contactList_->blockSignals(false);
    addContact(QStringLiteral("AI 助手"));
    for (const QString& u : std::as_const(users_)) {
        if (u != myNick_)
            addContact(u);
    }
    const QList<QListWidgetItem*> matches =
        contactList_->findItems(current, Qt::MatchExactly);
    if (!matches.isEmpty())
        contactList_->setCurrentItem(matches.first());
    else
        contactList_->setCurrentRow(0);
    statusLabel_->setText(
        QStringLiteral("在线 %1 人").arg(users_.size()));
    refreshSelfPanel();
}

void ChatWindow::onUserJoined(const QString& nick, const QVariantMap& userInfo)
{
    userInfo_.insert(nick, userInfo);
    const QString dhStr =
        userInfo.value(QStringLiteral("dhPublic")).toString();
    if (!dhStr.isEmpty())
        peerDh_.insert(nick, dhStr.toULongLong());
    if (nick == myNick_) {
        refreshSelfPanel();
        return;
    }
    statusLabel_->setText(QStringLiteral("%1 上线了").arg(nick));
}

void ChatWindow::onUserLeft(const QString& nick)
{
    statusLabel_->setText(QStringLiteral("%1 离线了").arg(nick));
    if (currentContact_ == nick)
        contactList_->setCurrentRow(0);
}

void ChatWindow::onMessage(const ChatMessage& msg)
{
    if (msg.type == QStringLiteral("chat")) {
        if (msg.from == myNick_)
            return; // 自己的消息由本地渲染
        if (!users_.contains(msg.from)) {
            users_ << msg.from;
            updateUsers(users_, userInfo_);
        }
        if (msg.payload.value(QStringLiteral("enc")).toInt() == 1) {
            // 端到端加密消息：用与该发送方共享的密钥解密
            const QByteArray key = peerKey(msg.from);
            if (!key.isEmpty()) {
                const QByteArray iv = QByteArray::fromBase64(
                    msg.payload.value(QStringLiteral("iv"))
                        .toString().toLatin1());
                const QByteArray cipher = QByteArray::fromBase64(
                    msg.payload.value(QStringLiteral("data"))
                        .toString().toLatin1());
                const QByteArray plain =
                    CryptoUtil::decrypt(cipher, key, iv);
                if (!plain.isEmpty()) {
                    appendPeerMessage(msg.from, QString::fromUtf8(plain),
                                      msg.msgId);
                    return;
                }
            }
            appendPeerMessage(
                msg.from, QStringLiteral("🔒 收到加密消息，但无法解密"),
                msg.msgId);
            return;
        }
        appendPeerMessage(msg.from, msg.text, msg.msgId);
        return;
    }
    if (msg.type == QStringLiteral("ai_chunk")) {
        if (streamingMsgId_.isEmpty()) {
            startStreaming(msg.msgId);
        } else if (streamingMsgId_ != msg.msgId) {
            // 异常情况：上一个流还没结束又来新流，直接结束旧的
            if (streamingBubble_)
                streamingBubble_->finishStream(streamFull_);
            stopStreaming();
            startStreaming(msg.msgId);
        }
        streamFull_ += msg.text;
        streamPending_ += msg.text;
        if (!streamTimer_.isActive())
            streamTimer_.start();
        return;
    }
    if (msg.type == QStringLiteral("ai_done")) {
        if (streamingMsgId_ == msg.msgId && streamingBubble_) {
            streamTimer_.stop();
            streamingBubble_->finishStream(msg.text);
            aiSession_.addAssistant(msg.text);
            saveMessage(QStringLiteral("AI 助手"),
                        QStringLiteral("AI 助手"),
                        QStringLiteral("ai"), msg.text);
            stopStreaming();
        } else {
            MessageBubble* b = addBubble(MessageBubble::KindAi,
                                         QStringLiteral("AI 助手"),
                                         msg.text, true, msg.msgId);
            bubblesByMsgId_[msg.msgId] = b;
            aiUserTextByMsg_[msg.msgId] = lastAiUserText_;
            aiSession_.addAssistant(msg.text);
            saveMessage(QStringLiteral("AI 助手"),
                        QStringLiteral("AI 助手"),
                        QStringLiteral("ai"), msg.text);
        }
        scrollToBottom();
        return;
    }
    if (msg.type == QStringLiteral("ai_error")) {
        streamTimer_.stop();
        if (streamingMsgId_ == msg.msgId && streamingBubble_) {
            streamingBubble_->showError(msg.text);
            stopStreaming();
        } else if (!streamingMsgId_.isEmpty() && streamingBubble_) {
            streamingBubble_->showError(msg.text);
            stopStreaming();
        } else {
            MessageBubble* b = addBubble(MessageBubble::KindAi,
                                         QStringLiteral("AI 助手"), {}, false);
            b->showError(msg.text);
        }
        scrollToBottom();
        return;
    }
    if (msg.type == QStringLiteral("ai_analyze")) {
        MessageBubble* b = bubblesByMsgId_.value(msg.msgId);
        if (!b)
            return;
        const QString sentiment =
            msg.payload.value(QStringLiteral("sentiment")).toString();
        QString label;
        const QString emoji = emojiForSentiment(sentiment, &label);
        b->setSentiment(emoji, QStringLiteral("情感：%1").arg(label));

        if (currentContact_ != QStringLiteral("AI 助手") &&
            bubbleOwner_.value(msg.msgId) == currentContact_) {
            sidePanel_->showTranslation(
                msg.payload.value(QStringLiteral("translation")).toString());
            sidePanel_->showSentiment(emoji + QStringLiteral(" ") + label);
            const QStringList sugg =
                msg.payload.value(QStringLiteral("suggestions"))
                    .toStringList();
            if (!sugg.isEmpty())
                suggestionBar_->setSuggestions(sugg);
        }
        return;
    }
}

void ChatWindow::showServerError(const QString& text)
{
    statusLabel_->setText(text);
}

void ChatWindow::reset()
{
    stopStreaming();
    currentContact_.clear();
    aiSession_.clear();
    aiSessionLoaded_ = false;
    sessionIds_.clear();
    historyCache_.clear();
    historyLoaded_.clear();
    bubblesByMsgId_.clear();
    bubbleOwner_.clear();
    aiUserTextByMsg_.clear();
    clearMsgArea();
    suggestionBar_->clearSuggestions();
    sidePanel_->clearAll();
    input_->clear();
    if (selfName_)
        selfName_->clear();
    if (selfAvatar_)
        selfAvatar_->clear();
}

void ChatWindow::refreshSelfPanel()
{
    if (!selfName_ || myNick_.isEmpty())
        return;
    selfName_->setText(myNick_);
    selfAvatar_->setPixmap(AvatarUtil::resolveRounded(
        userInfo_.value(myNick_).toMap()
            .value(QStringLiteral("avatar")).toMap(),
        false, myNick_, 40));
}

void ChatWindow::rebuildDhMap()
{
    peerDh_.clear();
    for (auto it = userInfo_.constBegin(); it != userInfo_.constEnd(); ++it) {
        const QString dhStr =
            it.value().toMap().value(QStringLiteral("dhPublic")).toString();
        if (!dhStr.isEmpty())
            peerDh_.insert(it.key(), dhStr.toULongLong());
    }
}

QByteArray ChatWindow::peerKey(const QString& nick) const
{
    if (dhPrivate_ == 0)
        return {};
    const auto it = peerDh_.constFind(nick);
    if (it == peerDh_.constEnd() || it.value() == 0)
        return {};
    return CryptoUtil::deriveKey(
        CryptoUtil::dhShared(dhPrivate_, it.value()));
}

void ChatWindow::addContact(const QString& name)
{
    auto* item = new QListWidgetItem(name, contactList_);
    item->setData(kAiContactRole,
                  name == QStringLiteral("AI 助手"));
    item->setToolTip(name == QStringLiteral("AI 助手")
                         ? QStringLiteral("与 AI 大模型多轮对话")
                         : QStringLiteral("与在线用户聊天"));
}

void ChatWindow::switchContact(const QString& name)
{
    if (name.isEmpty() || name == currentContact_)
        return;
    stopStreaming();
    currentContact_ = name;
    clearMsgArea();
    suggestionBar_->clearSuggestions();
    sidePanel_->clearAll();

    const qint64 sid = ensureSessionId(name);
    if (!historyLoaded_.contains(name)) {
        historyLoaded_[name] = true;
        historyCache_[name] = HistoryService::loadMessages(sid);
    }

    // AI 会话：把历史喂回上下文，支持重启后多轮连贯
    if (name == QStringLiteral("AI 助手") && !aiSessionLoaded_) {
        aiSessionLoaded_ = true;
        aiSession_.clear();
        for (const DbMessage& m : std::as_const(historyCache_[name])) {
            if (m.sender == myNick_)
                aiSession_.addUser(m.payload);
            else
                aiSession_.addAssistant(m.payload);
        }
    }
    renderHistory(name, historyCache_.value(name));
    statusLabel_->setText(
        name == QStringLiteral("AI 助手")
            ? QStringLiteral("AI 智能助手 · 多轮对话")
            : QStringLiteral("正在与 %1 聊天").arg(name));
    input_->setFocus();
}

qint64 ChatWindow::ensureSessionId(const QString& name)
{
    auto it = sessionIds_.constFind(name);
    if (it != sessionIds_.constEnd())
        return it.value();
    const QString kind =
        name == QStringLiteral("AI 助手") ? QStringLiteral("ai")
                                          : QStringLiteral("peer");
    const qint64 id = HistoryService::ensureSession(name, kind);
    sessionIds_.insert(name, id);
    return id;
}

void ChatWindow::sendCurrent()
{
    const QString text = input_->text().trimmed();
    if (text.isEmpty() || currentContact_.isEmpty())
        return;
    input_->clear();
    if (currentContact_ == QStringLiteral("AI 助手"))
        aiChat(text);
    else
        peerChat(currentContact_, text);
}

void ChatWindow::aiChat(const QString& text, bool addToSession)
{
    lastAiUserText_ = text;
    const QString msgId =
        QUuid::createUuid().toString(QUuid::WithoutBraces);

    MessageBubble* ub = addBubble(MessageBubble::KindSelf, myNick_,
                                  text, false, msgId);
    bubblesByMsgId_[msgId] = ub;
    bubbleOwner_[msgId] = QStringLiteral("AI 助手");
    saveMessage(QStringLiteral("AI 助手"), myNick_,
                QStringLiteral("text"), text);

    if (addToSession)
        aiSession_.addUser(text);
    aiUserTextByMsg_[msgId] = text;

    ChatMessage m;
    m.type = QStringLiteral("ai_chat");
    m.from = myNick_;
    m.msgId = msgId;
    m.payload[QStringLiteral("messages")] = aiSession_.buildRequest();
    if (client_)
        client_->send(m);
    startStreaming(msgId);
}

void ChatWindow::peerChat(const QString& to, const QString& text)
{
    const QString msgId =
        QUuid::createUuid().toString(QUuid::WithoutBraces);

    MessageBubble* b = addBubble(MessageBubble::KindSelf, myNick_,
                                 text, false, msgId);
    bubblesByMsgId_[msgId] = b;
    bubbleOwner_[msgId] = to;
    saveMessage(to, myNick_, QStringLiteral("text"), text);

    ChatMessage m;
    m.type = QStringLiteral("chat");
    m.from = myNick_;
    m.to = to;
    m.msgId = msgId;
    const QByteArray key = peerKey(to);
    if (!key.isEmpty()) {
        // 端到端加密：只有对方能解密，服务器只转发密文
        QByteArray iv;
        const QByteArray cipher =
            CryptoUtil::encrypt(text.toUtf8(), key, &iv);
        m.payload[QStringLiteral("enc")] = 1;
        m.payload[QStringLiteral("iv")] =
            QString::fromLatin1(iv.toBase64());
        m.payload[QStringLiteral("data")] =
            QString::fromLatin1(cipher.toBase64());
    } else {
        m.text = text;
    }
    if (client_)
        client_->send(m);
}

void ChatWindow::startStreaming(const QString& msgId)
{
    stopStreaming();
    streamingMsgId_ = msgId;
    streamingBubble_ = addBubble(MessageBubble::KindAi,
                                 QStringLiteral("AI 助手"), {}, false, msgId);
    bubblesByMsgId_[msgId] = streamingBubble_;
    bubbleOwner_[msgId] = QStringLiteral("AI 助手");
    streamPending_.clear();
    streamFull_.clear();
    streamTimer_.start();
}

void ChatWindow::stopStreaming()
{
    streamTimer_.stop();
    streamingMsgId_.clear();
    streamingBubble_ = nullptr;
    streamPending_.clear();
    streamFull_.clear();
}

void ChatWindow::onStreamTick()
{
    if (!streamingBubble_) {
        streamTimer_.stop();
        return;
    }
    int end = qMin(3, streamPending_.size());
    if (end <= 0) {
        streamTimer_.stop();
        return;
    }
    // 避免把 emoji（UTF-16 代理对）从中间切开
    if (end < streamPending_.size() &&
        streamPending_.at(end - 1).isHighSurrogate() &&
        streamPending_.at(end).isLowSurrogate())
        ++end;
    const QString delta = streamPending_.left(end);
    streamPending_.remove(0, end);
    streamingBubble_->appendStreamText(delta);
    scrollToBottom();
}

MessageBubble* ChatWindow::addBubble(MessageBubble::Kind kind,
                                     const QString& sender,
                                     const QString& text, bool markdown,
                                     const QString& msgId)
{
    QVariantMap avatar;
    if (kind != MessageBubble::KindAi)
        avatar = userInfo_.value(sender).toMap()
                     .value(QStringLiteral("avatar")).toMap();
    auto* bubble = new MessageBubble(kind, sender, avatar, msgContainer_);
    bubble->setMsgId(msgId);
    if (!text.isEmpty())
        bubble->setText(text, markdown);
    if (kind == MessageBubble::KindAi)
        connect(bubble, &MessageBubble::regenerateRequested,
                this, &ChatWindow::onRegenerateRequested);
    msgLayout_->insertWidget(msgLayout_->count() - 1, bubble);
    scrollToBottom();
    return bubble;
}

void ChatWindow::appendPeerMessage(const QString& from, const QString& text,
                                   const QString& msgId)
{
    MessageBubble* b = addBubble(MessageBubble::KindPeer, from,
                                 text, false, msgId);
    bubblesByMsgId_[msgId] = b;
    bubbleOwner_[msgId] = from;
    saveMessage(from, from, QStringLiteral("text"), text);
    requestAnalyze(msgId, text);
}

void ChatWindow::saveMessage(const QString& contact, const QString& sender,
                             const QString& kind, const QString& payload)
{
    const qint64 sid = ensureSessionId(contact);
    HistoryService::saveMessageAsync(
        sid, sender, kind, payload,
        QDateTime::currentDateTime().toString(Qt::ISODate));
}

void ChatWindow::requestAnalyze(const QString& msgId, const QString& text)
{
    ChatMessage m;
    m.type = QStringLiteral("ai_analyze_req");
    m.from = myNick_;
    m.msgId = msgId;
    m.text = text;
    if (client_)
        client_->send(m);
}

void ChatWindow::renderHistory(const QString& contact,
                               const QVector<DbMessage>& msgs)
{
    for (const DbMessage& m : msgs) {
        MessageBubble::Kind kind;
        bool markdown = false;
        if (contact == QStringLiteral("AI 助手")) {
            markdown = true;
            kind = m.sender == myNick_ ? MessageBubble::KindSelf
                                       : MessageBubble::KindAi;
        } else {
            kind = m.sender == myNick_ ? MessageBubble::KindSelf
                                       : MessageBubble::KindPeer;
        }
        MessageBubble* b = addBubble(kind, m.sender, m.payload, markdown);
        if (!m.sentiment.isEmpty()) {
            QString label;
            b->setSentiment(emojiForSentiment(m.sentiment, &label),
                            QStringLiteral("情感：%1").arg(label));
        }
    }
}

void ChatWindow::clearMsgArea()
{
    while (QLayoutItem* item = msgLayout_->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    msgLayout_->addStretch(1);
    bubblesByMsgId_.clear();
    bubbleOwner_.clear();
    aiUserTextByMsg_.clear();
}

void ChatWindow::scrollToBottom()
{
    QScrollBar* bar = scrollArea_->verticalScrollBar();
    QTimer::singleShot(0, bar, [bar] {
        bar->setValue(bar->maximum());
    });
}

void ChatWindow::onSuggestionClicked(const QString& text)
{
    input_->setText(text);
    sendCurrent();
    suggestionBar_->clearSuggestions();
}

void ChatWindow::onRegenerateRequested(const QString& msgId)
{
    if (currentContact_ != QStringLiteral("AI 助手"))
        return;
    const QString userText = aiUserTextByMsg_.value(msgId);
    if (userText.isEmpty())
        return;

    MessageBubble* old = bubblesByMsgId_.value(msgId);
    if (old) {
        msgLayout_->removeWidget(old);
        delete old;
        bubblesByMsgId_.remove(msgId);
    }
    aiSession_.removeLastAssistant();
    aiChat(userText, /*addToSession=*/false);
}

QString ChatWindow::emojiForSentiment(const QString& sentiment,
                                      QString* labelOut)
{
    QString label = QStringLiteral("中性");
    QString emoji = QStringLiteral("😐");
    if (sentiment == QLatin1String("positive")) {
        emoji = QStringLiteral("😊");
        label = QStringLiteral("积极");
    } else if (sentiment == QLatin1String("negative")) {
        emoji = QStringLiteral("😟");
        label = QStringLiteral("消极");
    }
    if (labelOut)
        *labelOut = label;
    return emoji;
}
