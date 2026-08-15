#include "MessageBubble.h"

#include "ui/MarkdownRenderer.h"

#include <QHash>
#include <QFrame>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextOption>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

// 圆形头像
QPixmap roundedAvatar(const QPixmap& src, int size)
{
    QPixmap out(size, size);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.addEllipse(0, 0, size, size);
    p.setClipPath(path);
    p.drawPixmap(0, 0, src.scaled(size, size,
                                  Qt::KeepAspectRatioByExpanding,
                                  Qt::SmoothTransformation));
    return out;
}

// 解析头像：内置索引 / 用户上传图片(base64) / AI 机器人头像
QPixmap resolveAvatar(const QVariantMap& avatar, bool isAi,
                      const QString& nick)
{
    if (isAi) {
        QPixmap ai(QStringLiteral(":/avatars/avatar_ai.png"));
        return ai.isNull() ? QPixmap(QStringLiteral(":/avatars/avatar_1.png"))
                           : ai;
    }

    const QString kind =
        avatar.value(QStringLiteral("kind")).toString();
    if (kind == QLatin1String("image")) {
        const QByteArray data = QByteArray::fromBase64(
            avatar.value(QStringLiteral("data")).toString().toUtf8());
        QPixmap pm;
        if (pm.loadFromData(data) && !pm.isNull())
            return pm;
    } else if (kind == QLatin1String("builtin")) {
        const int idx = qBound(
            1, avatar.value(QStringLiteral("index")).toInt(), 6);
        QPixmap pm(
            QStringLiteral(":/avatars/avatar_%1.png").arg(idx));
        if (!pm.isNull())
            return pm;
    }

    // 兜底：按昵称哈希固定选一张，保证同一昵称头像一致
    const int idx = static_cast<int>(qHash(nick)) % 6 + 1;
    return QPixmap(QStringLiteral(":/avatars/avatar_%1.png").arg(idx));
}

// 带"指向头像的尖角"的气泡背景：圆角矩形 + 尖角
class BubbleFrame : public QWidget
{
public:
    BubbleFrame(MessageBubble::Kind kind, bool tailOnLeft,
                QWidget* parent = nullptr)
        : QWidget(parent), kind_(kind), tailOnLeft_(tailOnLeft)
    {
    }

    void setContent(QWidget* content)
    {
        auto* lay = new QVBoxLayout(this);
        lay->setContentsMargins(tailOnLeft_ ? 18 : 10, 8,
                                tailOnLeft_ ? 10 : 18, 6);
        lay->setSpacing(4);
        lay->addWidget(content);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QColor fill, border;
        switch (kind_) {
        case MessageBubble::KindSelf:
            fill = QColor(0x95, 0xec, 0x69);
            break;
        case MessageBubble::KindPeer:
            fill = QColor(0xff, 0xff, 0xff);
            border = QColor(0xe0, 0xe4, 0xec);
            break;
        default:
            fill = QColor(0xee, 0xf3, 0xff);
            border = QColor(0xdb, 0xe5, 0xfb);
            break;
        }

        const QRect r = rect();
        const int tailW = 9;
        const int tailH = 16;
        const QRect box = tailOnLeft_
                              ? QRect(r.left() + tailW, r.top(),
                                      r.width() - tailW, r.height())
                              : QRect(r.left(), r.top(),
                                      r.width() - tailW, r.height());

        QPainterPath path;
        path.addRoundedRect(QRectF(box), 10, 10);

        // 尖角指向头像一侧，垂直位置对齐头像中线附近
        const int ty = box.top() + 12;
        if (tailOnLeft_) {
            path.moveTo(box.left(), ty + 1);
            path.lineTo(r.left(), ty + tailH / 2);
            path.lineTo(box.left(), ty + tailH - 1);
            path.closeSubpath();
        } else {
            path.moveTo(box.right(), ty + 1);
            path.lineTo(r.right(), ty + tailH / 2);
            path.lineTo(box.right(), ty + tailH - 1);
            path.closeSubpath();
        }

        p.setPen(kind_ == MessageBubble::KindSelf
                     ? QPen(Qt::NoPen)
                     : QPen(border, 1));
        p.setBrush(fill);
        p.drawPath(path);
    }

private:
    MessageBubble::Kind kind_;
    bool tailOnLeft_;
};

} // namespace

MessageBubble::MessageBubble(Kind kind, const QString& sender,
                             const QVariantMap& avatar, QWidget* parent)
    : QWidget(parent), kind_(kind), sender_(sender)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(8);

    const QPixmap pm =
        roundedAvatar(resolveAvatar(avatar, kind_ == KindAi, sender_), 40);
    auto* avatarLabel = new QLabel(this);
    avatarLabel->setPixmap(pm);
    avatarLabel->setFixedSize(40, 40);

    body_ = new QTextBrowser(this);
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

    auto* bottomRow = new QHBoxLayout;
    bottomRow->setSpacing(6);
    if (kind_ == KindAi) {
        regenButton_ = new QToolButton(this);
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
    sentimentLabel_ = new QLabel(this);
    sentimentLabel_->setStyleSheet(
        QStringLiteral("font-size:14px;background:transparent;"));
    sentimentLabel_->hide();
    bottomRow->addWidget(sentimentLabel_);

    auto* content = new QWidget(this);
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(4);
    contentLayout->addWidget(body_);
    contentLayout->addLayout(bottomRow);

    auto* frame = new BubbleFrame(kind_, kind_ != KindSelf, this);
    frame->setContent(content);
    bubbleFrame_ = frame;

    auto* vbox = new QVBoxLayout;
    vbox->setSpacing(3);
    if (kind_ != KindSelf) {
        senderLabel_ = new QLabel(sender_, this);
        senderLabel_->setStyleSheet(
            QStringLiteral("color:#999999;font-size:12px;"));
        vbox->addWidget(senderLabel_);
    }
    vbox->addWidget(bubbleFrame_);
    vbox->addStretch(1);

    if (kind_ == KindSelf) {
        layout->addStretch(1);
        layout->addLayout(vbox);
        layout->addWidget(avatarLabel);
    } else {
        layout->addWidget(avatarLabel);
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
