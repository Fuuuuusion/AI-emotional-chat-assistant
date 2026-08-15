#include "ui/MainWindow.h"

#include "common/Protocol.h"
#include "database/HistoryService.h"
#include "ui/MarkdownRenderer.h"

#include <QApplication>
#include <QFont>
#include <QJsonDocument>
#include <QTextStream>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

static int runSelfTest(QTextStream& out)
{
    int pass = 0;
    int fail = 0;
    auto check = [&](bool ok, const char* name) {
        out << (ok ? "[PASS] " : "[FAIL] ") << name << Qt::endl;
        ok ? ++pass : ++fail;
    };

    // 1. 协议往返
    ChatMessage m;
    m.type = QStringLiteral("chat");
    m.from = QStringLiteral("张三");
    m.text = QStringLiteral("你好");
    const ChatMessage back = ChatMessage::fromJson(m.toFrame().mid(4));
    check(back.type == m.type && back.from == m.from && back.text == m.text,
          "协议 JSON 往返一致");

    // 2. Markdown 渲染
    const QString html = MarkdownRenderer::toHtml(
        QStringLiteral("# 标题\n**加粗** `代码`\n```cpp\nint a;\n```"));
    check(html.contains(QStringLiteral("<h1>")) &&
              html.contains(QStringLiteral("<b>")) &&
              html.contains(QStringLiteral("<code>")) &&
              html.contains(QStringLiteral("<pre class=\"code\">")),
          "Markdown 渲染（标题/加粗/代码块）");

    // 3. 历史消息持久化
    check(HistoryService::selftest(), "SQLite 历史消息持久化");

    out << QStringLiteral("自检结果：%1 通过，%2 失败").arg(pass).arg(fail)
        << Qt::endl;
    return fail == 0 ? 0 : 1;
}

int main(int argc, char** argv)
{
#ifdef Q_OS_WIN
    SetConsoleOutputCP(CP_UTF8);
#endif
    QApplication app(argc, argv);
    app.setFont(QFont(QStringLiteral("Microsoft YaHei"), 10));

    QTextStream out(stdout);
    if (app.arguments().contains(QStringLiteral("--selftest")))
        return runSelfTest(out);

    MainWindow w;
    w.show();
    return app.exec();
}
