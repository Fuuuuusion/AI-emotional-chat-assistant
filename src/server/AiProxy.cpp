#include "AiProxy.h"

#include "common/Config.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkReply>
#include <QNetworkRequest>

AiProxy::AiProxy(const ServerConfig& cfg, QObject* parent)
    : QObject(parent), cfg_(cfg)
{
}

bool AiProxy::enabled() const
{
    if (cfg_.provider == QStringLiteral("demo"))
        return true;
    if (cfg_.provider == QStringLiteral("pollinations"))
        return true; // 免 key 免费服务
    if (cfg_.provider == QStringLiteral("ollama"))
        return true;
    return !cfg_.apiKey.isEmpty();
}

QString AiProxy::endpoint() const
{
    QString base = cfg_.baseUrl;
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    if (cfg_.provider == QStringLiteral("ollama"))
        return base + QStringLiteral("/api/chat");
    if (cfg_.provider == QStringLiteral("pollinations"))
        return base + QStringLiteral("/openai"); // 免 key，OpenAI 兼容
    return base + QStringLiteral("/chat/completions");
}

QByteArray AiProxy::buildBody(const QVariantList& messages, bool stream) const
{
    QJsonArray arr;
    for (const QVariant& v : messages) {
        const QVariantMap m = v.toMap();
        QJsonObject o;
        o[QStringLiteral("role")] = m.value(QStringLiteral("role")).toString();
        o[QStringLiteral("content")] =
            m.value(QStringLiteral("content")).toString();
        arr.append(o);
    }
    QJsonObject body;
    body[QStringLiteral("model")] = cfg_.model;
    body[QStringLiteral("stream")] = stream;
    body[QStringLiteral("messages")] = arr;
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

QNetworkRequest AiProxy::makeRequest() const
{
    const QUrl url(endpoint());
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader,
                  QStringLiteral("application/json"));
    if (cfg_.provider != QStringLiteral("ollama") && !cfg_.apiKey.isEmpty()) {
        req.setRawHeader("Authorization",
                         "Bearer " + cfg_.apiKey.toUtf8());
    }
    req.setTransferTimeout(60000);
    return req;
}

void AiProxy::chatAsync(const QString& clientId, const QString& msgId,
                        const QVariantList& messages)
{
    if (cfg_.provider == QStringLiteral("demo")) {
        runDemo(clientId, msgId);
        return;
    }

    QNetworkReply* reply = nam_.post(makeRequest(), buildBody(messages, true));
    active_.insert(reply, AiRequest{clientId, msgId, {}, {}, false, {}});

    connect(reply, &QNetworkReply::readyRead, this, [this, reply] {
        auto it = active_.find(reply);
        if (it == active_.end())
            return;
        parseStream(it.value(), reply->readAll());
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (!active_.contains(reply)) {
            reply->deleteLater();
            return;
        }
        AiRequest req = active_.take(reply);
        const int status = reply->attribute(
            QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = reply->error() == QNetworkReply::NoError && status == 200;
        if (!ok) {
            emit error(req.clientId, req.msgId,
                       QStringLiteral("AI 请求失败：%1 (%2)")
                           .arg(reply->errorString())
                           .arg(status));
            reply->deleteLater();
            return;
        }
        const QByteArray tail = reply->readAll();
        if (!tail.isEmpty())
            parseStream(req, tail);
        reply->deleteLater();

        if (req.full.isEmpty()) {
            emit error(req.clientId, req.msgId,
                       QStringLiteral("AI 返回内容为空"));
            return;
        }
        emit done(req.clientId, req.msgId, req.full);
    });
}

void AiProxy::analyzeAsync(const QString& clientId, const QString& msgId,
                           const QString& text)
{
    if (cfg_.provider == QStringLiteral("demo")) {
        QVariantMap r;
        r[QStringLiteral("sentiment")] = QStringLiteral("neutral");
        r[QStringLiteral("translation")] = QString();
        r[QStringLiteral("suggestions")] =
            QStringList{QStringLiteral("哈哈，有意思"),
                        QStringLiteral("然后呢？"),
                        QStringLiteral("详细说说")};
        emit analyzeResult(clientId, msgId, r);
        return;
    }

    QVariantList messages;
    QVariantMap sys;
    sys[QStringLiteral("role")] = QStringLiteral("system");
    sys[QStringLiteral("content")] = QStringLiteral(
        "你是消息分析助手。对给定消息只返回一个严格 JSON 对象，不要输出任何其他内容："
        "{\"sentiment\":\"positive|neutral|negative\","
        "\"translation\":\"翻译（原文为中文则翻译成英文，原文为英文则翻译成中文）\","
        "\"suggestions\":[\"回复建议1\",\"回复建议2\",\"回复建议3\"]}");
    QVariantMap user;
    user[QStringLiteral("role")] = QStringLiteral("user");
    user[QStringLiteral("content")] = text;
    messages << sys << user;

    QNetworkReply* reply = nam_.post(makeRequest(), buildBody(messages, false));
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, clientId, msgId] {
                handleAnalyzeFinished(reply, clientId, msgId);
            });
}

void AiProxy::handleAnalyzeFinished(QNetworkReply* reply,
                                    const QString& clientId,
                                    const QString& msgId)
{
    const QByteArray data = reply->readAll();
    const int status = reply->attribute(
        QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool ok = reply->error() == QNetworkReply::NoError && status == 200;
    reply->deleteLater();

    QVariantMap fallback;
    fallback[QStringLiteral("sentiment")] = QStringLiteral("neutral");
    fallback[QStringLiteral("translation")] = QString();
    fallback[QStringLiteral("suggestions")] = QStringList();

    if (!ok) {
        emit analyzeResult(clientId, msgId, fallback);
        return;
    }

    QString content;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error == QJsonParseError::NoError) {
        if (cfg_.provider == QStringLiteral("ollama")) {
            content = doc.object()
                          .value(QStringLiteral("message"))
                          .toObject()
                          .value(QStringLiteral("content"))
                          .toString();
        } else {
            content = doc.object()
                          .value(QStringLiteral("choices"))
                          .toArray()
                          .at(0)
                          .toObject()
                          .value(QStringLiteral("message"))
                          .toObject()
                          .value(QStringLiteral("content"))
                          .toString();
        }
    }

    content = content.trimmed();
    if (content.startsWith(QStringLiteral("```"))) {
        const int nl = content.indexOf(QLatin1Char('\n'));
        if (nl >= 0)
            content = content.mid(nl + 1);
        const int end = content.lastIndexOf(QStringLiteral("```"));
        if (end >= 0)
            content = content.left(end);
        content = content.trimmed();
    }

    QVariantMap result = fallback;
    QJsonDocument rdoc = QJsonDocument::fromJson(content.toUtf8(), &err);
    if (err.error == QJsonParseError::NoError && rdoc.isObject()) {
        const QJsonObject o = rdoc.object();
        const QString s = o.value(QStringLiteral("sentiment"))
                              .toString()
                              .toLower();
        result[QStringLiteral("sentiment")] =
            (s == QLatin1String("positive") || s == QLatin1String("negative") ||
             s == QLatin1String("neutral"))
                ? s
                : QStringLiteral("neutral");
        result[QStringLiteral("translation")] =
            o.value(QStringLiteral("translation")).toString();
        QStringList sugg;
        const QJsonArray arr = o.value(QStringLiteral("suggestions")).toArray();
        for (int i = 0; i < qMin(arr.size(), 3); ++i)
            sugg << arr.at(i).toString();
        result[QStringLiteral("suggestions")] = sugg;
    }
    emit analyzeResult(clientId, msgId, result);
}

void AiProxy::parseStream(AiRequest& req, const QByteArray& data)
{
    req.sse.append(data);
    int pos = -1;
    while ((pos = req.sse.indexOf("\n\n")) >= 0) {
        const QByteArray event = req.sse.left(pos);
        req.sse.remove(0, pos + 2);
        processEvent(req, event);
    }
}

void AiProxy::processEvent(AiRequest& req, const QByteArray& event)
{
    const QList<QByteArray> lines = event.split('\n');
    for (const QByteArray& raw : lines) {
        QByteArray line = raw.trimmed();
        if (!line.startsWith("data:"))
            continue;
        QByteArray data = line.mid(5).trimmed();
        if (data == "[DONE]") {
            req.done = true;
            continue;
        }
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
        if (err.error != QJsonParseError::NoError)
            continue;

        QString content;
        if (cfg_.provider == QStringLiteral("ollama")) {
            content = doc.object()
                            .value(QStringLiteral("message"))
                            .toObject()
                            .value(QStringLiteral("content"))
                            .toString();
            if (doc.object().value(QStringLiteral("done")).toBool(false))
                req.done = true;
        } else {
            content = doc.object()
                            .value(QStringLiteral("choices"))
                            .toArray()
                            .at(0)
                            .toObject()
                            .value(QStringLiteral("delta"))
                            .toObject()
                            .value(QStringLiteral("content"))
                            .toString();
        }
        if (!req.carry.isEmpty()) {
            content = req.carry + content;
            req.carry.clear();
        }
        // 防止把 emoji 等代理对从中间切开（某些 API 会在事件边界拆分 UTF-16）
        if (!content.isEmpty() &&
            content.at(content.size() - 1).isHighSurrogate()) {
            req.carry = content.right(1);
            content.chop(1);
        }
        if (!content.isEmpty()) {
            req.full += content;
            emit chunk(req.clientId, req.msgId, content);
        }
    }
}

void AiProxy::runDemo(const QString& clientId, const QString& msgId)
{
    const QString full = QStringLiteral(
        "你好！我是 AI 助手（演示模式）🤖\n\n"
        "当前 config.ini 的 provider 是 demo，"
        "所以我用内置文本模拟流式输出。\n\n"
        "配置真实模型后我可以：\n"
        "- 多轮连贯对话\n"
        "- 流式打字机输出\n"
        "- 情感分析 / 实时翻译 / 回复建议\n\n"
        "代码示例：\n"
        "```cpp\n"
        "qDebug() << \"Hello AI\";\n"
        "```\n\n"
        "请告诉我你的问题吧！");

    auto* timer = new QTimer(this);
    timer->setInterval(30);
    demoJobs_.insert(timer, DemoJob{clientId, msgId, full, 0, timer});
    connect(timer, &QTimer::timeout, this, [this, timer] {
        auto it = demoJobs_.find(timer);
        if (it == demoJobs_.end()) {
            timer->stop();
            timer->deleteLater();
            return;
        }
        DemoJob& job = it.value();
        int end = job.pos + qMin(3, job.full.size() - job.pos);
        if (end <= job.pos) {
            emit done(job.clientId, job.msgId, job.full);
            demoJobs_.erase(it);
            timer->stop();
            timer->deleteLater();
            return;
        }
        // 切分点落在代理对中间时，把低位代理一起带走
        if (end < job.full.size() &&
            job.full.at(end - 1).isHighSurrogate() &&
            job.full.at(end).isLowSurrogate())
            ++end;
        emit chunk(job.clientId, job.msgId,
                   job.full.mid(job.pos, end - job.pos));
        job.pos = end;
    });
    timer->start();
}
