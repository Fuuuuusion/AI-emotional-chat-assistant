#include "DatabaseManager.h"

#include <QDateTime>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QUuid>

DatabaseManager::DatabaseManager(const QString& dbPath)
    : dbPath_(dbPath)
{
}

DatabaseManager::~DatabaseManager()
{
    if (db_.isValid()) {
        db_.close();
        QSqlDatabase::removeDatabase(connName_);
    }
}

bool DatabaseManager::open(QString* error)
{
    connName_ = QStringLiteral("chatdb_") +
                QUuid::createUuid().toString(QUuid::WithoutBraces);
    db_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName_);
    db_.setDatabaseName(dbPath_);
    if (!db_.open()) {
        if (error)
            *error = db_.lastError().text();
        return false;
    }

    QSqlQuery q(db_);
    q.exec(QStringLiteral("PRAGMA journal_mode=WAL;"));
    q.exec(QStringLiteral("PRAGMA busy_timeout=3000;"));
    q.exec(QStringLiteral("PRAGMA foreign_keys=ON;"));
    return createSchema(error);
}

bool DatabaseManager::createSchema(QString* error)
{
    QSqlQuery q(db_);
    const bool ok =
        q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS sessions ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "name TEXT NOT NULL UNIQUE,"
            "kind TEXT NOT NULL DEFAULT 'peer',"
            "created_at TEXT NOT NULL)")) &&
        q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS messages ("
            "id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "session_id INTEGER NOT NULL,"
            "sender TEXT NOT NULL,"
            "kind TEXT NOT NULL DEFAULT 'text',"
            "payload TEXT NOT NULL,"
            "sentiment TEXT DEFAULT '',"
            "translation TEXT DEFAULT '',"
            "ts TEXT NOT NULL,"
            "FOREIGN KEY(session_id) REFERENCES sessions(id))"));
    if (!ok && error)
        *error = q.lastError().text();
    return ok;
}

qint64 DatabaseManager::ensureSession(const QString& name, const QString& kind)
{
    QSqlQuery find(db_);
    find.prepare(QStringLiteral("SELECT id FROM sessions WHERE name=?"));
    find.addBindValue(name);
    if (find.exec() && find.next())
        return find.value(0).toLongLong();

    QSqlQuery insert(db_);
    insert.prepare(QStringLiteral(
        "INSERT INTO sessions(name, kind, created_at) VALUES(?,?,?)"));
    insert.addBindValue(name);
    insert.addBindValue(kind);
    insert.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    if (!insert.exec())
        return -1;
    return insert.lastInsertId().toLongLong();
}

bool DatabaseManager::addMessage(qint64 sessionId, const QString& sender,
                                 const QString& kind, const QString& payload,
                                 const QString& ts)
{
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "INSERT INTO messages(session_id, sender, kind, payload, ts) "
        "VALUES(?,?,?,?,?)"));
    q.addBindValue(sessionId);
    q.addBindValue(sender);
    q.addBindValue(kind);
    q.addBindValue(payload);
    q.addBindValue(ts);
    return q.exec();
}

QVector<DbSession> DatabaseManager::loadSessions()
{
    QVector<DbSession> out;
    QSqlQuery q(QStringLiteral(
                    "SELECT id, name, kind, created_at FROM sessions ORDER BY id"),
                db_);
    while (q.next()) {
        DbSession s;
        s.id = q.value(0).toLongLong();
        s.name = q.value(1).toString();
        s.kind = q.value(2).toString();
        s.createdAt = q.value(3).toString();
        out.append(s);
    }
    return out;
}

QVector<DbMessage> DatabaseManager::loadMessages(qint64 sessionId)
{
    QVector<DbMessage> out;
    QSqlQuery q(db_);
    q.prepare(QStringLiteral(
        "SELECT id, session_id, sender, kind, payload, sentiment, "
        "translation, ts FROM messages WHERE session_id=? ORDER BY id"));
    q.addBindValue(sessionId);
    if (!q.exec())
        return out;
    while (q.next()) {
        DbMessage m;
        m.id = q.value(0).toLongLong();
        m.sessionId = q.value(1).toLongLong();
        m.sender = q.value(2).toString();
        m.kind = q.value(3).toString();
        m.payload = q.value(4).toString();
        m.sentiment = q.value(5).toString();
        m.translation = q.value(6).toString();
        m.ts = q.value(7).toString();
        out.append(m);
    }
    return out;
}
