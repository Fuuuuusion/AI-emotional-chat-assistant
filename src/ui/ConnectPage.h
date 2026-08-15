#pragma once

#include <QVariant>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QToolButton;

// 连接页：填写服务器地址、端口、昵称，连接聊天服务器
class ConnectPage : public QWidget
{
    Q_OBJECT
public:
    explicit ConnectPage(QWidget* parent = nullptr);

    void setStatus(const QString& text, bool error = false);

signals:
    void connectRequested(const QString& host, quint16 port,
                          const QString& nick, const QVariantMap& avatar);

private:
    void selectBuiltin(int index);
    void uploadAvatar();

    QLineEdit* hostEdit_ = nullptr;
    QSpinBox* portEdit_ = nullptr;
    QLineEdit* nickEdit_ = nullptr;
    QPushButton* connectButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QList<QToolButton*> avatarButtons_;
    QPushButton* uploadButton_ = nullptr;
    QVariantMap avatar_; // {kind:builtin, index:N} 或 {kind:image, data:base64}
};
