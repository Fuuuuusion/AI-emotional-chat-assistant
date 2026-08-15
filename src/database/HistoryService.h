#pragma once

#include "database/DatabaseManager.h"

// 历史消息服务：主线程做轻量读写，写库用 QtConcurrent 异步执行
// （每次写在一个线程池工作线程里，使用独立数据库连接，不阻塞 UI）。
class HistoryService
{
public:
    static void setDbPath(const QString& path) { dbPath_ = path; }
    static QString dbPath() { return dbPath_; }

    static qint64 ensureSession(const QString& name, const QString& kind);
    static QVector<DbSession> loadSessions();
    static QVector<DbMessage> loadMessages(qint64 sessionId);

    // 异步写一条消息（立即返回）
    static void saveMessageAsync(qint64 sessionId, const QString& sender,
                                 const QString& kind, const QString& payload,
                                 const QString& ts);

    // 临时库自检
    static bool selftest();

private:
    static QString dbPath_;
};
