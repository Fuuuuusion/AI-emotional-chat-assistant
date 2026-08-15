#pragma once

#include <QSqlDatabase>
#include <QString>
#include <QVector>

struct DbSession
{
    qint64 id = 0;
    QString name;
    QString kind; // peer=人 / ai=AI 助手
    QString createdAt;
};

struct DbMessage
{
    qint64 id = 0;
    qint64 sessionId = 0;
    QString sender;
    QString kind; // text / ai
    QString payload;
    QString sentiment;
    QString translation;
    QString ts;
};

// SQLite 持久化：每个实例使用独立连接（连接名唯一），可跨线程安全创建。
class DatabaseManager
{
public:
    explicit DatabaseManager(const QString& dbPath);
    ~DatabaseManager();

    bool open(QString* error = nullptr);

    qint64 ensureSession(const QString& name, const QString& kind);
    bool addMessage(qint64 sessionId, const QString& sender,
                    const QString& kind, const QString& payload,
                    const QString& ts);
    QVector<DbSession> loadSessions();
    QVector<DbMessage> loadMessages(qint64 sessionId);

private:
    bool createSchema(QString* error);

    QString dbPath_;
    QString connName_;
    QSqlDatabase db_;
};
