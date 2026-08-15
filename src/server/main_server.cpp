#include "common/Config.h"
#include "common/ConsoleOutput.h"
#include "common/Protocol.h"
#include "server/ChatServer.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

// 协议编解码自检：不依赖网络，验证分帧/合帧/JSON 往返
static int runSelfTest()
{
    int pass = 0;
    int fail = 0;
    auto check = [&](bool ok, const char* name) {
        consolePrint(QStringLiteral("%1 %2")
                         .arg(ok ? QStringLiteral("[PASS]")
                                 : QStringLiteral("[FAIL]"))
                         .arg(QString::fromUtf8(name)));
        ok ? ++pass : ++fail;
    };

    ChatMessage m;
    m.type = QStringLiteral("chat");
    m.from = QStringLiteral("张三");
    m.to = QStringLiteral("李四");
    m.msgId = QStringLiteral("abc-123");
    m.text = QStringLiteral("你好，AI 助手！");
    m.payload[QStringLiteral("kind")] = QStringLiteral("text");

    const QByteArray frame = m.toFrame();
    check(frame.size() == 4 + static_cast<int>(
                               QJsonDocument(m.toJson()).toJson(
                                   QJsonDocument::Compact).size()),
          "帧长度 = 4 字节头 + JSON 长度");

    // 模拟 TCP 粘包/半包：拆成多段喂入
    FrameCodec codec;
    const QVector<QByteArray> parts1 = codec.feed(frame.left(2));
    check(parts1.isEmpty(), "半包不产生完整帧");
    const QVector<QByteArray> parts2 = codec.feed(frame.mid(2));
    check(parts2.size() == 1, "补齐后得到一帧");

    const ChatMessage back = ChatMessage::fromJson(parts2.first());
    check(back.type == m.type && back.from == m.from && back.to == m.to &&
              back.text == m.text && back.msgId == m.msgId,
          "JSON 往返一致");

    // 两个帧拼在一起一次喂入
    FrameCodec codec2;
    const QVector<QByteArray> both =
        codec2.feed(m.toFrame() + m.toFrame());
    check(both.size() == 2, "粘包一次解析出两帧");

    // 超大帧保护
    FrameCodec codec3;
    QByteArray bad(4, '\0');
    bad[0] = static_cast<char>(0x7f); // 长度 > 4MB
    check(codec3.feed(bad).isEmpty() && codec3.feed(QByteArray(100, 'x')).isEmpty(),
          "超大帧被丢弃");

    consolePrint(QStringLiteral("自检结果：%1 通过，%2 失败")
                     .arg(pass).arg(fail));
    return fail == 0 ? 0 : 1;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    const QStringList args = app.arguments();
    if (args.contains(QStringLiteral("--selftest")))
        return runSelfTest();

    QString configPath = defaultConfigPath();
    const int cfgIdx = args.indexOf(QStringLiteral("--config"));
    if (cfgIdx >= 0 && cfgIdx + 1 < args.size())
        configPath = args.at(cfgIdx + 1);

    const ServerConfig cfg = loadConfig(configPath);
    ChatServer server(cfg);
    QObject::connect(&server, &ChatServer::logMessage,
                     [](const QString& line) {
                         consolePrint(
                             QDateTime::currentDateTime()
                                     .toString(QStringLiteral("HH:mm:ss")) +
                             QStringLiteral("  ") + line);
                     });

    QString error;
    if (!server.start(&error)) {
        consolePrint(QStringLiteral("启动失败：%1").arg(error));
        return 1;
    }
    return app.exec();
}
