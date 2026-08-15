#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

// 连接页：填写服务器地址、端口、昵称，连接聊天服务器
class ConnectPage : public QWidget
{
    Q_OBJECT
public:
    explicit ConnectPage(QWidget* parent = nullptr);

    void setStatus(const QString& text, bool error = false);

signals:
    void connectRequested(const QString& host, quint16 port,
                          const QString& nick);

private:
    QLineEdit* hostEdit_ = nullptr;
    QSpinBox* portEdit_ = nullptr;
    QLineEdit* nickEdit_ = nullptr;
    QPushButton* connectButton_ = nullptr;
    QLabel* statusLabel_ = nullptr;
};
