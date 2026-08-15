#pragma once

#include <QWidget>

class QLabel;
class QVBoxLayout;

// 右侧边栏：实时翻译 + 情感分析结果
class SidePanel : public QWidget
{
    Q_OBJECT
public:
    explicit SidePanel(QWidget* parent = nullptr);

    void showTranslation(const QString& text);
    void showSentiment(const QString& label);
    void clearAll();

private:
    QVBoxLayout* layout_ = nullptr;
    QLabel* translationValue_ = nullptr;
    QLabel* sentimentValue_ = nullptr;
};
