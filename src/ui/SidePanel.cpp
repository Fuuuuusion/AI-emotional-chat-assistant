#include "SidePanel.h"

#include <QLabel>
#include <QScrollArea>
#include <QVBoxLayout>

SidePanel::SidePanel(QWidget* parent)
    : QWidget(parent)
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setStyleSheet(
        QStringLiteral("QScrollArea{background:#fafbfc;border:none;}"));

    auto* content = new QWidget;
    layout_ = new QVBoxLayout(content);
    layout_->setContentsMargins(12, 12, 12, 12);
    layout_->setSpacing(8);

    auto* title = new QLabel(QStringLiteral("AI 增强"), content);
    title->setStyleSheet(
        QStringLiteral("font-size:15px;font-weight:bold;color:#333;"));
    layout_->addWidget(title);

    auto* transTitle = new QLabel(QStringLiteral("实时翻译"), content);
    transTitle->setStyleSheet(
        QStringLiteral("font-size:12px;color:#999;"));
    layout_->addWidget(transTitle);

    translationValue_ = new QLabel(QStringLiteral("暂无"), content);
    translationValue_->setWordWrap(true);
    translationValue_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    translationValue_->setStyleSheet(
        QStringLiteral("font-size:13px;color:#333;"));
    layout_->addWidget(translationValue_);

    auto* sentiTitle = new QLabel(QStringLiteral("情感分析"), content);
    sentiTitle->setStyleSheet(
        QStringLiteral("font-size:12px;color:#999;"));
    layout_->addWidget(sentiTitle);

    sentimentValue_ = new QLabel(QStringLiteral("暂无"), content);
    sentimentValue_->setStyleSheet(
        QStringLiteral("font-size:15px;color:#333;"));
    layout_->addWidget(sentimentValue_);

    auto* hint = new QLabel(
        QStringLiteral("选中对方消息后，这里会显示翻译结果与情感标注。"),
        content);
    hint->setWordWrap(true);
    hint->setStyleSheet(
        QStringLiteral("font-size:11px;color:#bbb;"));
    layout_->addWidget(hint);
    layout_->addStretch(1);

    scroll->setWidget(content);
    outer->addWidget(scroll);
    setFixedWidth(240);
}

void SidePanel::showTranslation(const QString& text)
{
    translationValue_->setText(text.isEmpty() ? QStringLiteral("（无翻译）")
                                              : text);
}

void SidePanel::showSentiment(const QString& label)
{
    sentimentValue_->setText(label);
}

void SidePanel::clearAll()
{
    translationValue_->setText(QStringLiteral("暂无"));
    sentimentValue_->setText(QStringLiteral("暂无"));
}
