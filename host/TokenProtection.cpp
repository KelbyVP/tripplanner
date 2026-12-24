#include "TokenProtection.h"

#include <QByteArray>

#include <utility>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dpapi.h>
#endif

namespace {

const QString kDpapiPrefix = QStringLiteral("dpapi:");

bool identityProtect(const QString &plain, QString *out, QString *error)
{
    if (error)
        error->clear();
    if (out)
        *out = plain;
    return true;
}

bool identityUnprotect(const QString &stored, QString *out, QString *error)
{
    if (error)
        error->clear();
    if (out)
        *out = stored;
    return true;
}

#ifdef Q_OS_WIN
bool dpapiProtect(const QString &plain, QString *out, QString *error)
{
    if (error)
        error->clear();
    const QByteArray utf8 = plain.toUtf8();
    DATA_BLOB inBlob{};
    inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(utf8.constData()));
    inBlob.cbData = static_cast<DWORD>(utf8.size());
    DATA_BLOB outBlob{};
    if (!CryptProtectData(&inBlob, nullptr, nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
        if (error) {
            *error = QStringLiteral("Windows DPAPI failed to protect stored token (error %1)")
                         .arg(static_cast<qulonglong>(GetLastError()));
        }
        return false;
    }
    const QByteArray encrypted(reinterpret_cast<const char *>(outBlob.pbData),
                               static_cast<int>(outBlob.cbData));
    LocalFree(outBlob.pbData);
    if (out)
        *out = kDpapiPrefix + QString::fromLatin1(encrypted.toBase64());
    return true;
}

bool dpapiUnprotect(const QString &stored, QString *out, QString *error)
{
    if (error)
        error->clear();
    const QByteArray encoded = stored.mid(kDpapiPrefix.size()).trimmed().toLatin1();
    const QByteArray decoded = QByteArray::fromBase64(
        encoded, QByteArray::AbortOnBase64DecodingErrors);
    if (decoded.isEmpty() && !encoded.isEmpty()) {
        if (error)
            *error = QStringLiteral("Windows DPAPI stored token is corrupt (invalid base64)");
        return false;
    }
    DATA_BLOB inBlob{};
    inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(decoded.constData()));
    inBlob.cbData = static_cast<DWORD>(decoded.size());
    DATA_BLOB outBlob{};
    if (!CryptUnprotectData(&inBlob, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
        if (error) {
            *error = QStringLiteral("Windows DPAPI failed to unprotect stored token (error %1)")
                         .arg(static_cast<qulonglong>(GetLastError()));
        }
        return false;
    }
    const QByteArray plain(reinterpret_cast<const char *>(outBlob.pbData),
                           static_cast<int>(outBlob.cbData));
    LocalFree(outBlob.pbData);
    if (out)
        *out = QString::fromUtf8(plain);
    return true;
}
#endif

} // namespace

TokenCodec::TokenCodec()
    : TokenCodec(QString(), identityProtect, identityUnprotect)
{
}

TokenCodec::TokenCodec(const QString &prefix, ProtectFn protect, UnprotectFn unprotect)
    : m_prefix(prefix)
    , m_protect(std::move(protect))
    , m_unprotect(std::move(unprotect))
{
}

TokenCodec TokenCodec::platform()
{
#ifdef Q_OS_WIN
    return TokenCodec(kDpapiPrefix, dpapiProtect, dpapiUnprotect);
#else
    return TokenCodec(QString(), identityProtect, identityUnprotect);
#endif
}

bool TokenCodec::isWrapped(const QString &value) const
{
    if (!wraps())
        return false;
    return value.trimmed().startsWith(m_prefix);
}

bool TokenCodec::seal(const QString &plain, QString *sealed, QString *error) const
{
    if (error)
        error->clear();
    if (sealed)
        sealed->clear();
    if (plain.isEmpty())
        return true;
    if (!wraps()) {
        if (sealed)
            *sealed = plain;
        return true;
    }
    if (!m_protect) {
        if (error)
            *error = QStringLiteral("token protection is not configured");
        return false;
    }
    QString protectedValue;
    if (!m_protect(plain, &protectedValue, error) || protectedValue.isEmpty()) {
        if (error && error->isEmpty())
            *error = QStringLiteral("token protection failed");
        return false;
    }
    if (!protectedValue.startsWith(m_prefix)) {
        if (error)
            *error = QStringLiteral("token protection did not stamp its wrapper prefix");
        return false;
    }
    if (sealed)
        *sealed = protectedValue;
    return true;
}

bool TokenCodec::open(const QString &stored, QString *plain, QString *error) const
{
    if (error)
        error->clear();
    if (plain)
        plain->clear();
    const QString trimmed = stored.trimmed();
    if (trimmed.isEmpty())
        return true;
    if (!wraps() || !trimmed.startsWith(m_prefix)) {
        if (plain)
            *plain = trimmed;
        return true;
    }
    if (!m_unprotect) {
        if (error)
            *error = QStringLiteral("token protection is not configured");
        return false;
    }
    QString opened;
    if (!m_unprotect(trimmed, &opened, error) || opened.isEmpty()) {
        if (error && error->isEmpty())
            *error = QStringLiteral("could not unprotect stored token");
        return false;
    }
    if (plain)
        *plain = opened.trimmed();
    return true;
}
