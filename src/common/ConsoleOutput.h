#pragma once

#include <QString>

#include <cstdio>
#include <string>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

// 向控制台输出一行文本。
// 中文 Windows 的控制台（cmd / PowerShell）默认按 GBK(CP936) 解码输出，
// Qt Creator 的输出面板也按本地代码页解码。所以这里把 QString
// 转成系统 ANSI 编码（中文系统即 GBK）再输出，避免中文乱码。
inline void consolePrint(const QString& line)
{
#ifdef Q_OS_WIN
    const QByteArray utf8 = line.toUtf8();
    const int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.constData(),
                                         utf8.size(), nullptr, 0);
    std::wstring w;
    w.resize(wlen);
    MultiByteToWideChar(CP_UTF8, 0, utf8.constData(), utf8.size(),
                        w.data(), wlen);
    const int alen = WideCharToMultiByte(CP_ACP, 0, w.data(), wlen,
                                         nullptr, 0, nullptr, nullptr);
    std::string a;
    a.resize(alen);
    WideCharToMultiByte(CP_ACP, 0, w.data(), wlen, a.data(), alen,
                        nullptr, nullptr);
    std::fputs(a.c_str(), stdout);
#else
    std::fputs(line.toUtf8().constData(), stdout);
#endif
    std::fputs("\n", stdout);
    std::fflush(stdout);
}
