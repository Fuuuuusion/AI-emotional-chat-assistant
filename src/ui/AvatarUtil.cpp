#include "AvatarUtil.h"

#include <QHash>
#include <QPainter>
#include <QPainterPath>

namespace AvatarUtil {
namespace {

// 原始头像（未裁剪）
QPixmap raw(const QVariantMap& avatar, bool isAi, const QString& nick)
{
    if (isAi) {
        QPixmap ai(QStringLiteral(":/avatars/avatar_ai.png"));
        return ai.isNull() ? QPixmap(QStringLiteral(":/avatars/avatar_1.png"))
                           : ai;
    }

    const QString kind =
        avatar.value(QStringLiteral("kind")).toString();
    if (kind == QLatin1String("image")) {
        const QByteArray data = QByteArray::fromBase64(
            avatar.value(QStringLiteral("data")).toString().toUtf8());
        QPixmap pm;
        if (pm.loadFromData(data) && !pm.isNull())
            return pm;
    } else if (kind == QLatin1String("builtin")) {
        const int idx = qBound(
            1, avatar.value(QStringLiteral("index")).toInt(), 6);
        QPixmap pm(
            QStringLiteral(":/avatars/avatar_%1.png").arg(idx));
        if (!pm.isNull())
            return pm;
    }

    // 兜底：按昵称哈希固定选一张，保证同一昵称头像一致
    const int idx = static_cast<int>(qHash(nick)) % 6 + 1;
    return QPixmap(QStringLiteral(":/avatars/avatar_%1.png").arg(idx));
}

} // namespace

QPixmap resolveRounded(const QVariantMap& avatar, bool isAi,
                       const QString& nick, int size)
{
    QPixmap out(size, size);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.addEllipse(0, 0, size, size);
    p.setClipPath(path);
    p.drawPixmap(0, 0,
                 raw(avatar, isAi, nick)
                     .scaled(size, size,
                             Qt::KeepAspectRatioByExpanding,
                             Qt::SmoothTransformation));
    return out;
}

} // namespace AvatarUtil
