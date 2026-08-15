#include "SuggestionBar.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

SuggestionBar::SuggestionBar(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    auto* title = new QLabel(QStringLiteral("回复建议"), this);
    title->setStyleSheet(
        QStringLiteral("color:#999999;font-size:12px;"));
    layout->addWidget(title);
    setVisible(false);
}

void SuggestionBar::setSuggestions(const QStringList& suggestions)
{
    auto* layout = qobject_cast<QHBoxLayout*>(this->layout());
    // 清掉旧按钮（保留第一个标题）
    while (layout->count() > 1) {
        QLayoutItem* item = layout->takeAt(1);
        delete item->widget();
        delete item;
    }
    for (const QString& s : suggestions) {
        if (s.trimmed().isEmpty())
            continue;
        auto* btn = new QPushButton(s.trimmed(), this);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(
            QStringLiteral("QPushButton{border:1px solid #d5dff5;"
                           "border-radius:12px;padding:4px 12px;"
                           "background:#eef3ff;color:#4a6cb8;font-size:12px;}"
                           "QPushButton:hover{background:#dde8ff;}"));
        connect(btn, &QPushButton::clicked, this,
                [this, s] { emit suggestionClicked(s.trimmed()); });
        layout->addWidget(btn);
    }
    setVisible(!suggestions.isEmpty());
}

void SuggestionBar::clearSuggestions()
{
    auto* layout = qobject_cast<QHBoxLayout*>(this->layout());
    while (layout->count() > 1) {
        QLayoutItem* item = layout->takeAt(1);
        delete item->widget();
        delete item;
    }
    setVisible(false);
}
