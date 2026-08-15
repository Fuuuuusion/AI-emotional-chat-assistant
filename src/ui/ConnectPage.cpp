#include "ConnectPage.h"

#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

ConnectPage::ConnectPage(QWidget* parent)
    : QWidget(parent)
{
    auto* outer = new QVBoxLayout(this);
    outer->addStretch(2);

    auto* card = new QWidget(this);
    card->setObjectName(QStringLiteral("connectCard"));
    card->setFixedWidth(380);
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(32, 28, 32, 28);
    cardLayout->setSpacing(14);

    auto* title = new QLabel(QStringLiteral("AI 智能聊天助手"), card);
    title->setObjectName(QStringLiteral("connectTitle"));
    title->setAlignment(Qt::AlignCenter);
    cardLayout->addWidget(title);

    auto* subtitle = new QLabel(
        QStringLiteral("TCP Socket 双端聊天 + LLM 多轮对话"), card);
    subtitle->setObjectName(QStringLiteral("connectSubtitle"));
    subtitle->setAlignment(Qt::AlignCenter);
    cardLayout->addWidget(subtitle);

    auto* form = new QFormLayout;
    form->setSpacing(10);

    hostEdit_ = new QLineEdit(QStringLiteral("127.0.0.1"), card);
    hostEdit_->setObjectName(QStringLiteral("connectInput"));
    form->addRow(QStringLiteral("服务器"), hostEdit_);

    portEdit_ = new QSpinBox(card);
    portEdit_->setRange(1, 65535);
    portEdit_->setValue(8899);
    portEdit_->setObjectName(QStringLiteral("connectInput"));
    form->addRow(QStringLiteral("端口"), portEdit_);

    nickEdit_ = new QLineEdit(card);
    nickEdit_->setPlaceholderText(QStringLiteral("输入昵称（1-16 字符）"));
    nickEdit_->setObjectName(QStringLiteral("connectInput"));
    form->addRow(QStringLiteral("昵称"), nickEdit_);
    cardLayout->addLayout(form);

    connectButton_ = new QPushButton(QStringLiteral("连 接"), card);
    connectButton_->setObjectName(QStringLiteral("connectButton"));
    connectButton_->setCursor(Qt::PointingHandCursor);
    connect(connectButton_, &QPushButton::clicked, this, [this] {
        emit connectRequested(hostEdit_->text().trimmed(),
                              static_cast<quint16>(portEdit_->value()),
                              nickEdit_->text().trimmed());
    });
    cardLayout->addWidget(connectButton_);

    statusLabel_ = new QLabel(card);
    statusLabel_->setObjectName(QStringLiteral("connectStatus"));
    statusLabel_->setAlignment(Qt::AlignCenter);
    statusLabel_->setWordWrap(true);
    cardLayout->addWidget(statusLabel_);

    outer->addWidget(card, 0, Qt::AlignHCenter);
    outer->addStretch(3);

    nickEdit_->setFocus();
}

void ConnectPage::setStatus(const QString& text, bool error)
{
    statusLabel_->setText(text);
    statusLabel_->setStyleSheet(error
                                    ? QStringLiteral("color:#c0392b;")
                                    : QStringLiteral("color:#888;"));
}
