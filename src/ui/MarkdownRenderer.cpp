#include "MarkdownRenderer.h"

#include <QRegularExpression>
#include <QStringList>
#include <QVector>

QString MarkdownRenderer::escape(const QString& s)
{
    QString out = s;
    out.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    out.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    out.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    out.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    return out;
}

namespace {

QString inlineFormat(const QString& text)
{
    QString s = text;
    // 行内代码（先处理，避免代码里的 * _ 被误判）
    s.replace(QRegularExpression(QStringLiteral("`([^`]+)`")),
              QStringLiteral("<code>\\1</code>"));
    // 加粗
    s.replace(QRegularExpression(QStringLiteral("\\*\\*([^*]+)\\*\\*")),
              QStringLiteral("<b>\\1</b>"));
    // 斜体
    s.replace(QRegularExpression(QStringLiteral("\\*([^*]+)\\*")),
              QStringLiteral("<i>\\1</i>"));
    // 链接
    s.replace(QRegularExpression(
                  QStringLiteral("\\[([^\\]]+)\\]\\((https?://[^\\s)]+)\\)")),
              QStringLiteral("<a href=\"\\2\">\\1</a>"));
    return s;
}

} // namespace

QString MarkdownRenderer::toHtml(const QString& md)
{
    QString html;
    const QStringList lines = md.split(QLatin1Char('\n'));

    bool inCode = false;
    QString codeBuf;
    QVector<QString> paragraph;
    QVector<QString> listBuf;
    bool inList = false;
    bool orderedList = false;

    auto flushParagraph = [&] {
        if (!paragraph.isEmpty()) {
            html += QStringLiteral("<p>") +
                    inlineFormat(paragraph.join(QStringLiteral("<br>"))) +
                    QStringLiteral("</p>");
            paragraph.clear();
        }
    };
    auto flushList = [&] {
        if (!inList)
            return;
        html += orderedList ? QStringLiteral("<ol>")
                            : QStringLiteral("<ul>");
        for (const QString& item : std::as_const(listBuf))
            html += QStringLiteral("<li>") + inlineFormat(item) +
                    QStringLiteral("</li>");
        html += orderedList ? QStringLiteral("</ol>")
                            : QStringLiteral("</ul>");
        listBuf.clear();
        inList = false;
    };

    for (const QString& rawLine : lines) {
        if (inCode) {
            if (rawLine.trimmed().startsWith(QStringLiteral("```"))) {
                inCode = false;
                html += QStringLiteral("<pre class=\"code\">") +
                        escape(codeBuf.trimmed()) +
                        QStringLiteral("</pre>");
                codeBuf.clear();
            } else {
                codeBuf += rawLine + QLatin1Char('\n');
            }
            continue;
        }

        const QString t = rawLine.trimmed();
        if (t.startsWith(QStringLiteral("```"))) {
            flushParagraph();
            flushList();
            inCode = true;
            codeBuf.clear();
            continue;
        }

        bool heading = false;
        for (int i = 1; i <= 6; ++i) {
            if (t.startsWith(QString(i, QLatin1Char('#')) + QLatin1Char(' '))) {
                flushParagraph();
                flushList();
                html += QStringLiteral("<h%1>%2</h%1>")
                            .arg(i)
                            .arg(inlineFormat(t.mid(i + 1)));
                heading = true;
                break;
            }
        }
        if (heading)
            continue;

        if (t.startsWith(QStringLiteral("> "))) {
            flushParagraph();
            flushList();
            html += QStringLiteral("<blockquote>") +
                    inlineFormat(t.mid(2)) +
                    QStringLiteral("</blockquote>");
            continue;
        }

        if (t.startsWith(QStringLiteral("- ")) ||
            t.startsWith(QStringLiteral("* "))) {
            flushParagraph();
            if (!inList || orderedList)
                flushList();
            inList = true;
            orderedList = false;
            listBuf.append(t.mid(2));
            continue;
        }

        const QRegularExpressionMatch m =
            QRegularExpression(QStringLiteral(R"(^\d+\.\s+(.*)$)"))
                .match(t);
        if (m.hasMatch()) {
            flushParagraph();
            if (!inList || !orderedList)
                flushList();
            inList = true;
            orderedList = true;
            listBuf.append(m.captured(1));
            continue;
        }

        flushList();
        if (t.isEmpty()) {
            flushParagraph();
            continue;
        }
        paragraph.append(rawLine);
    }

    flushParagraph();
    flushList();
    if (inCode) {
        html += QStringLiteral("<pre class=\"code\">") +
                escape(codeBuf) + QStringLiteral("</pre>");
    }
    if (html.isEmpty())
        html = QStringLiteral("<p></p>");
    return html;
}
