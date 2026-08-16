#pragma once

#include <QPixmap>
#include <QVariant>
#include <QString>

// 头像工具：解析头像（内置索引 / 上传图片 / AI 机器人 / 按昵称兜底），
// 统一裁成圆形。客户端 UI 共用。
namespace AvatarUtil {

QPixmap resolveRounded(const QVariantMap& avatar, bool isAi,
                       const QString& nick, int size);

} // namespace AvatarUtil
