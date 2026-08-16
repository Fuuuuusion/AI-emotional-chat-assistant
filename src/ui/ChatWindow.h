#pragma once

#include <QHash>
#include <QTimer>
#include <QWidget>

#include "client/ChatSession.h"
#include "common/Protocol.h"
#include "database/DatabaseManager.h"
#include "ui/MessageBubble.h"

class ChatClient;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QScrollArea;
class QVBoxLayout;
class SidePanel;
class SuggestionBar;

// 聊天主界面：左侧会话列表（AI 助手 + 在线用户），
// 中间消息区（气泡 + 流式打字机），右侧 AI 增强侧边栏，底部输入区。
class ChatWindow : public QWidget
{
    Q_OBJECT
public:
    explicit ChatWindow(QWidget* parent = nullptr);

    void init(ChatClient* client);
    void onLoginOk(const QString& nick, const QStringList& users,
                   const QVariantMap& userInfo, quint64 dhPrivate);
    void updateUsers(const QStringList& users, const QVariantMap& userInfo);
    void onUserJoined(const QString& nick, const QVariantMap& userInfo);
    void onUserLeft(const QString& nick);
    void onMessage(const ChatMessage& msg);
    void showServerError(const QString& text);
    void reset();

private slots:
    void onStreamTick();
    void onSuggestionClicked(const QString& text);
    void onRegenerateRequested(const QString& msgId);

private:
    void buildUi();
    void addContact(const QString& name);
    void switchContact(const QString& name);
    qint64 ensureSessionId(const QString& name);
    void sendCurrent();
    void aiChat(const QString& text, bool addToSession = true);
    void peerChat(const QString& to, const QString& text);
    void startStreaming(const QString& msgId);
    void stopStreaming();
    MessageBubble* addBubble(MessageBubble::Kind kind, const QString& sender,
                             const QString& text, bool markdown,
                             const QString& msgId = {});
    void appendPeerMessage(const QString& from, const QString& text,
                           const QString& msgId);
    void saveMessage(const QString& contact, const QString& sender,
                     const QString& kind, const QString& payload);
    void requestAnalyze(const QString& msgId, const QString& text);
    void renderHistory(const QString& contact, const QVector<DbMessage>& msgs);
    void clearMsgArea();
    void scrollToBottom();
    void refreshSelfPanel();
    void rebuildDhMap();
    QByteArray peerKey(const QString& nick) const;

    static QString emojiForSentiment(const QString& sentiment,
                                     QString* labelOut = nullptr);

    ChatClient* client_ = nullptr;
    QString myNick_;
    QString currentContact_;
    QStringList users_;

    QListWidget* contactList_ = nullptr;
    QWidget* selfPanel_ = nullptr;
    QLabel* selfAvatar_ = nullptr;
    QLabel* selfName_ = nullptr;
    QScrollArea* scrollArea_ = nullptr;
    QWidget* msgContainer_ = nullptr;
    QVBoxLayout* msgLayout_ = nullptr;
    QLineEdit* input_ = nullptr;
    QPushButton* sendButton_ = nullptr;
    SuggestionBar* suggestionBar_ = nullptr;
    SidePanel* sidePanel_ = nullptr;
    QLabel* statusLabel_ = nullptr;

    ChatSession aiSession_;
    bool aiSessionLoaded_ = false;
    QHash<QString, qint64> sessionIds_;
    QVariantMap userInfo_; // nick -> {avatar, dhPublic}
    QHash<QString, quint64> peerDh_; // nick -> DH 公钥
    quint64 dhPrivate_ = 0;
    QHash<QString, QVector<DbMessage>> historyCache_;
    QHash<QString, bool> historyLoaded_;
    QHash<QString, MessageBubble*> bubblesByMsgId_;
    QHash<QString, QString> bubbleOwner_;       // msgId -> 会话名
    QHash<QString, QString> aiUserTextByMsg_;   // AI msgId -> 触发它的用户消息

    QString streamingMsgId_;
    MessageBubble* streamingBubble_ = nullptr;
    QString streamPending_;
    QString streamFull_;
    QTimer streamTimer_;
    QString lastAiUserText_;
};
