#include "ConnectPage.h"

#include <QBuffer>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSize>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <utility>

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

    auto* avatarRow = new QHBoxLayout;
    avatarRow->setSpacing(6);
    for (int i = 1; i <= 6; ++i) {
        auto* btn = new QToolButton(card);
        btn->setIcon(QIcon(QStringLiteral(":/avatars/avatar_%1.png").arg(i)));
        btn->setIconSize(QSize(44, 44));
        btn->setFixedSize(48, 48);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setCheckable(true);
        btn->setProperty("avatarIndex", i);
        btn->setToolTip(QStringLiteral("默认头像 %1").arg(i));
        connect(btn, &QToolButton::clicked, this, [this, i] {
            selectBuiltin(i);
        });
        avatarButtons_ << btn;
        avatarRow->addWidget(btn);
    }
    uploadButton_ = new QPushButton(QStringLiteral("上传头像"), card);
    uploadButton_->setCursor(Qt::PointingHandCursor);
    uploadButton_->setStyleSheet(
        QStringLiteral("QPushButton{border:1px solid #d5dff5;"
                       "border-radius:8px;padding:6px 10px;"
                       "background:#eef3ff;color:#4a6cb8;font-size:12px;}"));
    connect(uploadButton_, &QPushButton::clicked,
            this, &ConnectPage::uploadAvatar);
    avatarRow->addWidget(uploadButton_);
    avatarRow->addStretch(1);
    cardLayout->addLayout(avatarRow);
    selectBuiltin(1);

    connectButton_ = new QPushButton(QStringLiteral("连 接"), card);
    connectButton_->setObjectName(QStringLiteral("connectButton"));
    connectButton_->setCursor(Qt::PointingHandCursor);
    connect(connectButton_, &QPushButton::clicked, this, [this] {
        emit connectRequested(hostEdit_->text().trimmed(),
                              static_cast<quint16>(portEdit_->value()),
                              nickEdit_->text().trimmed(),
                              avatar_);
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

void ConnectPage::selectBuiltin(int index)
{
    avatar_ = QVariantMap{
        {QStringLiteral("kind"), QStringLiteral("builtin")},
        {QStringLiteral("index"), index}};
    for (QToolButton* b : std::as_const(avatarButtons_)) {
        const bool selected =
            b->property("avatarIndex").toInt() == index;
        b->setChecked(selected);
        b->setStyleSheet(
            selected
                ? QStringLiteral("border:2px solid #4f74d0;"
                                 "border-radius:8px;")
                : QStringLiteral("border:1px solid #dde1e9;"
                                 "border-radius:8px;"));
    }
}

void ConnectPage::uploadAvatar()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择头像图片"), QString(),
        QStringLiteral("图片 (*.png *.jpg *.jpeg *.bmp)"));
    if (path.isEmpty())
        return;

    QImage img(path);
    if (img.isNull()) {
        setStatus(QStringLiteral("无法读取该图片"), true);
        return;
    }
    if (img.width() > 128 || img.height() > 128)
        img = img.scaled(128, 128, Qt::KeepAspectRatio,
                         Qt::SmoothTransformation);

    QByteArray png;
    QBuffer buf(&png);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");

    avatar_ = QVariantMap{
        {QStringLiteral("kind"), QStringLiteral("image")},
        {QStringLiteral("data"),
         QString::fromLatin1(png.toBase64())}};

    QPixmap pm;
    pm.loadFromData(png);
    uploadButton_->setIcon(QIcon(pm));
    uploadButton_->setIconSize(QSize(28, 28));
    uploadButton_->setText(QStringLiteral("已上传"));

    for (QToolButton* b : std::as_const(avatarButtons_)) {
        b->setChecked(false);
        b->setStyleSheet(QStringLiteral("border:1px solid #dde1e9;"
                                        "border-radius:8px;"));
    }
    setStatus(QStringLiteral("已选择自定义头像"));
}
