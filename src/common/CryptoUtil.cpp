#include "CryptoUtil.h"

#include <QCryptographicHash>
#include <QRandomGenerator>

namespace {

// 快速模幂：result = base^exp mod mod
// 用 unsigned __int128 承载两个 < 2^64 因子的乘积（< 2^128，不溢出）
quint64 modPow(quint64 base, quint64 exp, quint64 mod)
{
    quint64 result = 1;
    base %= mod;
    while (exp > 0) {
        if (exp & 1ULL)
            result = static_cast<quint64>(
                (static_cast<unsigned __int128>(result) * base) % mod);
        base = static_cast<quint64>(
            (static_cast<unsigned __int128>(base) * base) % mod);
        exp >>= 1;
    }
    return result;
}

// 密钥流异或：密钥流块 = SHA256(key || iv || 8 字节计数器)
QByteArray xorStream(const QByteArray& data, const QByteArray& key,
                     const QByteArray& iv)
{
    QByteArray out = data;
    qsizetype pos = 0;
    quint64 counter = 0;
    while (pos < out.size()) {
        QByteArray seed = key + iv;
        seed.append(reinterpret_cast<const char*>(&counter),
                    static_cast<int>(sizeof(counter)));
        ++counter;
        const QByteArray block =
            QCryptographicHash::hash(seed, QCryptographicHash::Sha256);
        for (int i = 0; i < block.size() && pos < out.size(); ++i, ++pos)
            out[pos] = out[pos] ^ block.at(i);
    }
    return out;
}

} // namespace

quint64 CryptoUtil::generatePrivateKey()
{
    // 随机数范围 [2, p-2]
    return QRandomGenerator::global()->bounded(kPrime - 2) + 2;
}

quint64 CryptoUtil::dhPublic(quint64 privateKey)
{
    return modPow(kGenerator, privateKey, kPrime);
}

quint64 CryptoUtil::dhShared(quint64 privateKey, quint64 peerPublic)
{
    return modPow(peerPublic, privateKey, kPrime);
}

QByteArray CryptoUtil::deriveKey(quint64 shared)
{
    QByteArray raw(static_cast<int>(sizeof(shared)), 0);
    for (int i = 0; i < static_cast<int>(sizeof(shared)); ++i)
        raw[i] = static_cast<char>((shared >> (8 * i)) & 0xFF);
    return QCryptographicHash::hash(raw, QCryptographicHash::Sha256);
}

QByteArray CryptoUtil::encrypt(const QByteArray& plain, const QByteArray& key,
                               QByteArray* ivOut)
{
    QByteArray iv(16, 0);
    QRandomGenerator::global()->fillRange(
        reinterpret_cast<quint32*>(iv.data()),
        static_cast<qsizetype>(iv.size() / 4));
    if (ivOut)
        *ivOut = iv;
    return xorStream(plain, key, iv);
}

QByteArray CryptoUtil::decrypt(const QByteArray& cipher, const QByteArray& key,
                               const QByteArray& iv)
{
    return xorStream(cipher, key, iv);
}

bool CryptoUtil::selftest()
{
    // 1) DH 双方算出相同共享密钥
    const quint64 a = generatePrivateKey();
    const quint64 b = generatePrivateKey();
    const quint64 sharedA = dhShared(a, dhPublic(b));
    const quint64 sharedB = dhShared(b, dhPublic(a));
    if (sharedA != sharedB)
        return false;

    // 2) 同一密钥加密/解密往返
    const QByteArray key = deriveKey(sharedA);
    const QByteArray plain("你好，端到端加密测试 hello 123");
    QByteArray iv;
    const QByteArray cipher = encrypt(plain, key, &iv);
    if (cipher == plain || iv.size() != 16)
        return false;
    if (decrypt(cipher, key, iv) != plain)
        return false;

    // 3) 错误密钥解密失败
    const QByteArray wrongKey = deriveKey(sharedA + 1);
    return decrypt(cipher, wrongKey, iv) != plain;
}
