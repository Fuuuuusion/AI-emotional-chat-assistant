#include "Config.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>

QString defaultConfigPath()
{
    const QString cwd = QDir::current().filePath(QStringLiteral("config.ini"));
    if (QFile::exists(cwd))
        return cwd;
    const QString appDir =
        QCoreApplication::applicationDirPath() + QStringLiteral("/config.ini");
    if (QFile::exists(appDir))
        return appDir;
    return cwd;
}

ServerConfig loadConfig(const QString& path)
{
    ServerConfig cfg;
    QSettings s(path, QSettings::IniFormat);

    s.beginGroup(QStringLiteral("server"));
    cfg.host = s.value(QStringLiteral("host"), cfg.host).toString();
    cfg.port = static_cast<quint16>(s.value(QStringLiteral("port"),
                                            static_cast<int>(cfg.port)).toUInt());
    s.endGroup();

    s.beginGroup(QStringLiteral("ai"));
    cfg.provider = s.value(QStringLiteral("provider"), cfg.provider)
                       .toString().toLower();
    cfg.baseUrl = s.value(QStringLiteral("base_url"), cfg.baseUrl).toString();
    cfg.model = s.value(QStringLiteral("model"), cfg.model).toString();
    cfg.apiKey = s.value(QStringLiteral("api_key")).toString().trimmed();
    s.endGroup();

    s.beginGroup(QStringLiteral("crypto"));
    cfg.cryptoEnabled = s.value(QStringLiteral("enabled"), false).toBool();
    cfg.cryptoKey =
        s.value(QStringLiteral("shared_key"), cfg.cryptoKey).toString();
    s.endGroup();

    return cfg;
}
