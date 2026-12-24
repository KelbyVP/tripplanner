#include "DriveTokenVault.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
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
    return encodeTokenRecord(access, refresh, expiresIn, scope,
                             TokenCodec::platform(), nullptr);
}

QString encodeTokenRecord(const QString &access, const QString &refresh,
                          int expiresIn, const QString &scope,
                          const TokenCodec &codec, QString *error)
{
    if (error)
        error->clear();
    QString storedRefresh = refresh;
    if (!refresh.isEmpty()) {
        QString sealError;
        if (!codec.seal(refresh, &storedRefresh, &sealError)
            || storedRefresh.isEmpty()) {
            if (error) {
                *error = sealError.isEmpty()
                    ? QStringLiteral("could not protect Drive refresh token")
                    : sealError;
            }
            return {};
        }
    }
    QJsonObject record;
    record.insert(QStringLiteral("access_token"), access);
    record.insert(QStringLiteral("refresh_token"), storedRefresh);
    record.insert(QStringLiteral("expires_in"), expiresIn);
    if (expiresIn > 0) {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const qint64 skew = expiresIn > 60 ? 60 : 0;
        record.insert(QStringLiteral("expires_at"), now + expiresIn - skew);
    }
    record.insert(QStringLiteral("scope"), scope);
    return QString::fromUtf8(QJsonDocument(record).toJson(QJsonDocument::Compact));
}

bool decodeTokenRecord(const QString &encoded, const TokenCodec &codec,
                       QJsonObject *recordOut, bool *needsMigration,
                       QString *error)
{
    if (error)
        error->clear();
    if (needsMigration)
        *needsMigration = false;
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(encoded.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    QJsonObject record = doc.object();
    const QJsonValue refreshValue = record.value(QStringLiteral("refresh_token"));
    const QString storedRefresh = refreshValue.toString();
    if (!storedRefresh.isEmpty()) {
        QString plainRefresh;
        QString openError;
        if (!codec.open(storedRefresh, &plainRefresh, &openError))
            return false;
        if (codec.wraps() && !codec.isWrapped(storedRefresh) && needsMigration)
            *needsMigration = true;
        record.insert(QStringLiteral("refresh_token"), plainRefresh);
    }
    if (recordOut)
        *recordOut = record;
    return true;
}

} // namespace DriveTokenVault
