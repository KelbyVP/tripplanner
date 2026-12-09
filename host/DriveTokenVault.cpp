#include "DriveTokenVault.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QUuid>

namespace DriveTokenVault {

QString mintPkceVerifier()
{
    quint32 raw[8];
    QRandomGenerator::system()->fillRange(raw);
    return QString::fromLatin1(
        QByteArray(reinterpret_cast<const char *>(raw), sizeof(raw))
            .toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

QString mintOAuthConsentToken()
{
    return QUuid::createUuid().toString(QUuid::Id128);
}

QString encodeTokenRecord(const QString &access, const QString &refresh,
                          int expiresIn, const QString &scope)
{
    QJsonObject record;
    record.insert(QStringLiteral("access_token"), access);
    record.insert(QStringLiteral("refresh_token"), refresh);
    record.insert(QStringLiteral("expires_in"), expiresIn);
    if (expiresIn > 0) {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const qint64 skew = expiresIn > 60 ? 60 : 0;
        record.insert(QStringLiteral("expires_at"), now + expiresIn - skew);
    }
    record.insert(QStringLiteral("scope"), scope);
    return QString::fromUtf8(QJsonDocument(record).toJson(QJsonDocument::Compact));
}

} // namespace DriveTokenVault
