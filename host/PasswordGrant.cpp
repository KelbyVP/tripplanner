#include "PasswordGrant.h"

#include "AssetLoginPool.h"

#include <kvp/auth/session.h>

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>

void settlePasswordGrant(AssetLogin &login, const QString &email, const QByteArray &body)
{
    const QJsonObject rec = QJsonDocument::fromJson(body).object();
    const QString token = rec.value(QStringLiteral("token")).toString();
    const QString userId = rec.value(QStringLiteral("record")).toObject()
                               .value(QStringLiteral("id")).toString();
    const kvp::Result<void> taken = login.session.adopt(
        token, kvp::auth::AuthIdentity{userId, email},
        kvp::auth::AuthMethod::Password, QDateTime::currentDateTimeUtc());
    if (!taken.ok()) {
        login.session.clear();
        login.error = QStringLiteral("login failed");
        login.gate.settle(false);
        return;
    }
    login.error.clear();
    login.gate.settle(true);
}
