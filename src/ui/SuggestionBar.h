#pragma once

#include <QWidget>

class QHBoxLayout;

// 智能回复建议栏：显示在输入框上方，点击即发送
class SuggestionBar : public QWidget
{
    Q_OBJECT
public:
    explicit SuggestionBar(QWidget* parent = nullptr);
    void setSuggestions(const QStringList& suggestions);
    void clearSuggestions();

signals:
    void suggestionClicked(const QString& text);
};
