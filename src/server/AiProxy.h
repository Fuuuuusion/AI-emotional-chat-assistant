#pragma once

#include "common/Config.h"

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QVariant>

// 服务器侧 AI 代理：
// 客户端把 AI 请求发到服务器，这里统一调用大模型（REST / SSE），
// 再把流式增量转发回对应客户端。API Key 只存在于服务器配置，客户端不接触。
class AiProxy : public QObject
{
    Q_OBJECT
public:
    explicit AiProxy(const ServerConfig& cfg, QObject* parent = nullptr);

    // demo/ollama 始终可用；deepseek 等需要配置 api_key
    bool enabled() const;
    QString provider() const { return cfg_.provider; }

    // 多轮对话（流式）：messages 为 [{role, content}, ...]
    void chatAsync(const QString& clientId, const QString& msgId,
                   const QVariantList& messages);
    // 情感 + 翻译 + 回复建议（合并为一次非流式请求）
    void analyzeAsync(const QString& clientId, const QString& msgId,
                      const QString& text);

signals:
    void chunk(const QString& clientId, const QString& msgId,
               const QString& delta);
    void done(const QString& clientId, const QString& msgId,
              const QString& full);
    void error(const QString& clientId, const QString& msgId,
               const QString& message);
    void analyzeResult(const QString& clientId, const QString& msgId,
                       const QVariantMap& result);

private:
    struct AiRequest
    {
        QString clientId;
        QString msgId;
        QString full;
        QByteArray sse;
        bool done = false;
        QString carry; // 上一块以孤立高位代理结尾时暂存，等下一块拼接
    };

    struct DemoJob
    {
        QString clientId;
        QString msgId;
        QString full;
        int pos = 0;
        QTimer* timer = nullptr;
    };

    QString endpoint() const;
    QByteArray buildBody(const QVariantList& messages, bool stream) const;
    QNetworkRequest makeRequest() const;

    void parseStream(AiRequest& req, const QByteArray& data);
    void processEvent(AiRequest& req, const QByteArray& event);

    void runDemo(const QString& clientId, const QString& msgId);
    void handleAnalyzeFinished(QNetworkReply* reply, const QString& clientId,
                               const QString& msgId);

    ServerConfig cfg_;
    QNetworkAccessManager nam_;
    QHash<QNetworkReply*, AiRequest> active_;
    QHash<QTimer*, DemoJob> demoJobs_;
};
