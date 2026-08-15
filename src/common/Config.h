#pragma once

#include <QString>

// 全局配置（对应 config.ini 的 [server]/[ai]/[crypto]）
struct ServerConfig
{
    QString host = QStringLiteral("127.0.0.1");
    quint16 port = 8899;

    // AI 后端：deepseek | ollama | demo
    QString provider = QStringLiteral("demo");
    QString baseUrl = QStringLiteral("https://api.deepseek.com/v1");
    QString model = QStringLiteral("deepseek-chat");
    QString apiKey;

    bool cryptoEnabled = false;
    QString cryptoKey = QStringLiteral("change-me");
};

// 依次查找 ./config.ini、exe 同目录 config.ini，找不到返回默认路径（用默认值）
QString defaultConfigPath();
ServerConfig loadConfig(const QString& path);
