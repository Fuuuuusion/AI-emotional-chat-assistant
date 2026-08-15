#pragma once

#include <QString>

// 轻量 Markdown -> HTML 渲染（标题/粗斜体/行内代码/代码块/列表/链接/引用）
class MarkdownRenderer
{
public:
    static QString toHtml(const QString& md);
    static QString escape(const QString& s);
};
