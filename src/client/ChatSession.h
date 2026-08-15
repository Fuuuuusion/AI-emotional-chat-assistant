#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QVariant>

// 多轮对话上下文：维护最近 N 轮 用户/助手 消息，
// 组装成 LLM 需要的 messages 数组（system + 历史 + 当前提问）。
class ChatSession
{
public:
    void clear();
    void addUser(const QString& text);
    void addAssistant(const QString& text);
    void removeLastAssistant();

    // 组装请求：system + 最近 N 轮历史（调用方需先 addUser 加入本次提问）
    QVariantList buildRequest() const;
    int turnCount() const { return turns_.size(); }

private:
    static QVariantMap turn(const QString& role, const QString& content);

    QList<QPair<QString, QString>> turns_; // (role, content)
    int maxTurns_ = 12;                    // 保留最近 12 轮
};
