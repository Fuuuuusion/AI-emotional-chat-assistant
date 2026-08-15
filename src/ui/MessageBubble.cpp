#include "MessageBubble.h"

#include "ui/MarkdownRenderer.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QTextBrowser>
#include <QTextDocument>
#include <QToolButton>
#include <QVBoxLayout>

MessageBubble::MessageBubble(Kind kind, const QString& sender, QWidget* parent)
    : QWidget(parent), kind_(kind), sender_(sender)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->setSpacing(8);

    auto makeAvatar = [](const QString& text) {
        auto* label = new QLabel(text);
        label->setFixedSize(36, 36);
        label->setAlignment(Qt::AlignCenter);
        return label;
    };

    bubble_ = new QFrame(this);
    bubble_->setObjectName(kind_ == KindSelf
                               ? QStringLiteral("bubbleSelf")
                               : (kind_ == KindPeer
                                      ? QStringLiteral("bubblePeer")
                                      : QStringLiteral("bubbleAi")));
    auto* bubbleLayout = new QVBoxLayout(bubble_);
    bubbleLayout->setContentsMargins(10, 8, 10, 6);
    bubbleLayout->setSpacing(4);

    body_ = new QTextBrowser(bubble_);
    body_->setReadOnly(true);
    body_->setFrameShape(QFrame::NoFrame);
    body_->setOpenLinks(false);
    body_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    body_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    body_->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    body_->setFixedWidth(kBodyWidth);
    body_->setStyleSheet(
        QStringLiteral("QTextBrowser{background:transparent;"
                       "border:none;color:#222222;font-size:14px;}"));
    bubbleLayout->addWidget(body_);

    auto* bottomRow = new QHBoxLayout;
    bottomRow->setSpacing(6);
    if (kind_ == KindAi) {
        regenButton_ = new QToolButton(bubble_);
        regenButton_->setText(QStringLiteral("↻ 重新生成"));
        regenButton_->setToolTip(QStringLiteral("重新生成这条 AI 回复"));
        regenButton_->setCursor(Qt::PointingHandCursor);
        regenButton_->setStyleSheet(
            QStringLiteral("QToolButton{border:none;color:#6a86d6;"
                           "font-size:11px;background:transparent;}"));
        connect(regenButton_, &QToolButton::clicked, this, [this] {
            emit regenerateRequested(msgId_);
        });
        bottomRow->addWidget(regenButton_);
    }
    bottomRow->addStretch(1);
    sentimentLabel_ = new QLabel(bubble_);
    sentimentLabel_->setStyleSheet(
        QStringLiteral("font-size:14px;background:transparent;"));
    sentimentLabel_->hide();
    bottomRow->addWidget(sentimentLabel_);
    bubbleLayout->addLayout(bottomRow);

    auto* vbox = new QVBoxLayout;
    vbox->setSpacing(3);
    if (kind_ != KindSelf) {
        senderLabel_ = new QLabel(sender_, this);
        senderLabel_->setStyleSheet(
            QStringLiteral("color:#999999;font-size:12px;"));
        vbox->addWidget(senderLabel_);
    }
    vbox->addWidget(bubble_);
    vbox->addStretch(1);

    if (kind_ == KindSelf) {
        layout->addStretch(1);
        layout->addLayout(vbox);
        // 自己的头像显示昵称首字（张三的窗口显示"张"，李四显示"李"），
        // 配合窗口标题，多开客户端时一眼能分清谁是谁
        layout->addWidget(makeAvatar(sender_.left(1)));
    } else if (kind_ == KindAi) {
        layout->addWidget(makeAvatar(QStringLiteral("AI")));
        layout->addLayout(vbox);
        layout->addStretch(1);
    } else {
        layout->addWidget(makeAvatar(sender_.left(1)));
        layout->addLayout(vbox);
        layout->addStretch(1);
    }
}

void MessageBubble::setText(const QString& text, bool markdown)
{
    raw_ = text;
    const QString html =
        markdown ? MarkdownRenderer::toHtml(text)
                 : MarkdownRenderer::escape(text).replace(
                       QLatin1Char('\n'), QStringLiteral("<br>"));
    body_->setHtml(QStringLiteral("<body style=\"color:#222;\">%1</body>")
                       .arg(html));
    adjustHeight();
}

void MessageBubble::appendStreamText(const QString& delta)
{
    raw_ += delta;
    body_->setHtml(QStringLiteral("<body style=\"color:#222;\">%1</body>")
                       .arg(MarkdownRenderer::escape(raw_)
                                .replace(QLatin1Char('\n'),
                                         QStringLiteral("<br>"))));
    adjustHeight();
}

void MessageBubble::finishStream(const QString& fullText)
{
    setText(fullText, true);
}

void MessageBubble::showError(const QString& message)
{
    raw_ = message;
    body_->setHtml(QStringLiteral(
                       "<body><span style=\"color:#c0392b;\">⚠ %1</span></body>")
                       .arg(MarkdownRenderer::escape(message)));
    adjustHeight();
}

void MessageBubble::setSentiment(const QString& emoji, const QString& tooltip)
{
    if (emoji.isEmpty()) {
        sentimentLabel_->hide();
        return;
    }
    sentimentLabel_->setText(emoji);
    sentimentLabel_->setToolTip(tooltip);
    sentimentLabel_->show();
}

void MessageBubble::adjustHeight()
{
    QTextDocument* doc = body_->document();
    const int margin = static_cast<int>(doc->documentMargin());
    doc->setTextWidth(kBodyWidth - 2 * margin - 4);
    const int h = static_cast<int>(doc->size().height()) + 2 * margin + 6;
    body_->setFixedHeight(h);
    updateGeometry();
}
