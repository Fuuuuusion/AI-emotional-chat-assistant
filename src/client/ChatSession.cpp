#include "ChatSession.h"

QVariantMap ChatSession::turn(const QString& role, const QString& content)
{
    QVariantMap m;
    m[QStringLiteral("role")] = role;
    m[QStringLiteral("content")] = content;
    return m;
}

void ChatSession::clear()
{
    turns_.clear();
}

void ChatSession::addUser(const QString& text)
{
    turns_.append(qMakePair(QStringLiteral("user"), text));
}

void ChatSession::addAssistant(const QString& text)
{
    turns_.append(qMakePair(QStringLiteral("assistant"), text));
}

void ChatSession::removeLastAssistant()
{
    if (!turns_.isEmpty() &&
        turns_.last().first == QLatin1String("assistant"))
        turns_.removeLast();
}

QVariantList ChatSession::buildRequest() const
{
    QVariantList out;
    out << turn(QStringLiteral("system"),
                QStringLiteral(
                    "你是一个友好的桌面 AI 智能聊天助手，用简洁、自然的语言回答用户。"
                    "支持多轮对话，回答可以用 Markdown 格式（代码块、列表等）。"));

    // 保留最近 maxTurns_ 轮
    const int keep = qMin(maxTurns_ * 2, turns_.size());
    const auto begin = turns_.constEnd() - keep;
    for (auto it = begin; it != turns_.constEnd(); ++it)
        out << turn(it->first, it->second);

    return out;
}
