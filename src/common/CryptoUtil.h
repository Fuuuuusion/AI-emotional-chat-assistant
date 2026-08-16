#pragma once

#include <QByteArray>
#include <QtGlobal>

// 端到端加密（演示级实现）：
// 1) Diffie-Hellman 密钥交换：双方各自生成随机私钥，公钥经服务器中转，
//    双方算出相同的共享密钥；服务器只看到公钥，拿不到私钥，无法解密。
// 2) 流加密：密钥流 = SHA-256(共享密钥 || IV || 块序号) 逐块生成，
//    与明文逐字节异或。
// 说明：64 位 DH 与哈希流密码属于教学演示；生产环境应使用
// X25519 / ECDH + AES-256-GCM。MinGW 支持 __int128，MSVC 需另做乘法取模。
class CryptoUtil
{
public:
    // 2^64 - 59，64 位范围内常见大素数
    static constexpr quint64 kPrime = 0xFFFFFFFFFFFFFFC5ULL;
    static constexpr quint64 kGenerator = 5;

    static quint64 generatePrivateKey(); // 随机私钥，范围 [2, p-2]
    static quint64 dhPublic(quint64 privateKey);      // g^a mod p
    static quint64 dhShared(quint64 privateKey,
                            quint64 peerPublic);      // g^(ab) mod p
    static QByteArray deriveKey(quint64 shared);      // SHA-256 -> 32 字节

    // 加密：随机 16 字节 IV；解密用同一 IV 与密钥
    static QByteArray encrypt(const QByteArray& plain, const QByteArray& key,
                              QByteArray* ivOut);
    static QByteArray decrypt(const QByteArray& cipher, const QByteArray& key,
                              const QByteArray& iv);

    static bool selftest();
};
