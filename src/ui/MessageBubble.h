#pragma once

#include <QWidget>

class QFrame;
class QLabel;
class QTextBrowser;
class QToolButton;

// 聊天气泡：人类消息（自己/对方）与 AI 消息三种样式
// - 自己：右对齐浅绿气泡
// - 对方：左对齐白色气泡
// - AI：左对齐浅蓝气泡 + 头像 + 重新生成按钮
class MessageBubble : public QWidget
{
    Q_OBJECT
public:
    enum Kind { KindSelf, KindPeer, KindAi };
    Q_ENUM(Kind)

    explicit MessageBubble(Kind kind, const QString& sender,
                           QWidget* parent = nullptr);

    void setText(const QString& text, bool markdown);
    void appendStreamText(const QString& delta);
    void finishStream(const QString& fullText);
    void showError(const QString& message);
    void setSentiment(const QString& emoji, const QString& tooltip);

    QString msgId() const { return msgId_; }
    void setMsgId(const QString& id) { msgId_ = id; }
    QString rawText() const { return raw_; }
    Kind kind() const { return kind_; }

signals:
    void regenerateRequested(const QString& msgId);

private:
    void adjustHeight();

    Kind kind_;
    QString sender_;
    QString msgId_;
    QString raw_;
    QFrame* bubble_ = nullptr;
    QTextBrowser* body_ = nullptr;
    QLabel* senderLabel_ = nullptr;
    QLabel* sentimentLabel_ = nullptr;
    QToolButton* regenButton_ = nullptr;

    static constexpr int kBodyWidth = 400;
};
