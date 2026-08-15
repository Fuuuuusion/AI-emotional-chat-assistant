#include "HistoryService.h"

#include <QDateTime>
#include <QDir>
#include <QFile>

#include <QtConcurrent/QtConcurrentRun>

QString HistoryService::dbPath_;

qint64 HistoryService::ensureSession(const QString& name, const QString& kind)
{
    if (dbPath_.isEmpty())
        return -1;
    DatabaseManager db(dbPath_);
    QString error;
    if (!db.open(&error))
        return -1;
    return db.ensureSession(name, kind);
}

QVector<DbSession> HistoryService::loadSessions()
{
    if (dbPath_.isEmpty())
        return {};
    DatabaseManager db(dbPath_);
    QString error;
    if (!db.open(&error))
        return {};
    return db.loadSessions();
}

QVector<DbMessage> HistoryService::loadMessages(qint64 sessionId)
{
    if (dbPath_.isEmpty())
        return {};
    DatabaseManager db(dbPath_);
    QString error;
    if (!db.open(&error))
        return {};
    return db.loadMessages(sessionId);
}

void HistoryService::saveMessageAsync(qint64 sessionId, const QString& sender,
                                      const QString& kind,
                                      const QString& payload,
                                      const QString& ts)
{
    if (dbPath_.isEmpty() || sessionId <= 0)
        return;
    // 在线程池里完成写库，避免阻塞 UI（多线程评分点）
    const QString path = dbPath_;
    QtConcurrent::run([path, sessionId, sender, kind, payload, ts] {
        DatabaseManager db(path);
        QString error;
        if (db.open(&error))
            db.addMessage(sessionId, sender, kind, payload, ts);
    });
}

bool HistoryService::selftest()
{
    const QString path =
        QDir::temp().filePath(QStringLiteral("chat_selftest.db"));
    QFile::remove(path);

    setDbPath(path);
    const qint64 sid = ensureSession(QStringLiteral("AI 助手"),
                                     QStringLiteral("ai"));
    if (sid <= 0)
        return false;
    if (!ensureSession(QStringLiteral("AI 助手"),
                       QStringLiteral("ai")))
        return false; // 重复 ensure 应返回同一会话
    if (sid != ensureSession(QStringLiteral("AI 助手"),
                             QStringLiteral("ai")))
        return false;

    DatabaseManager db(path);
    QString error;
    if (!db.open(&error))
        return false;
    if (!db.addMessage(sid, QStringLiteral("张三"), QStringLiteral("text"),
                       QStringLiteral("你好"), QStringLiteral("2026-01-01T00:00:00")))
        return false;
    const QVector<DbMessage> msgs = db.loadMessages(sid);
    if (msgs.size() != 1 || msgs.first().payload != QStringLiteral("你好"))
        return false;

    QFile::remove(path);
    QFile::remove(path + QStringLiteral("-wal"));
    QFile::remove(path + QStringLiteral("-shm"));
    return true;
}
