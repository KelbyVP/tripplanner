#include "DeviceRegisterChannel.h"
#include "IAssetTransport.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace {
const QLatin1StringView kRegisterPath("/api/tp/register");

QString messageFromBody(const QByteArray &body)
{
    const QJsonObject answer = QJsonDocument::fromJson(body).object();
    return answer.value(QStringLiteral("message")).toString();
}
}

DeviceRegisterChannel::DeviceRegisterChannel(IAssetTransport &transport)
    : m_transport(transport)
    , m_router(transport)
{
}

void DeviceRegisterChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url;
}

bool DeviceRegisterChannel::inFlight() const
{
    return m_inFlight;
}

QString DeviceRegisterChannel::lastError() const
{
    return m_lastError;
}

void DeviceRegisterChannel::fail(const QString &error,
                                 const std::function<void(const Registration &, const QString &)> &done)
{
    m_lastError = error;
    if (done)
        done(Registration(), error);
}

void DeviceRegisterChannel::registerDevice(const QString &inviteCode, const QString &label,
                                           const QString &platform,
                                           std::function<void(const Registration &, const QString &)> done)
{
    registerDevice(QString(), inviteCode, label, platform, QString(), std::move(done));
}

void DeviceRegisterChannel::registerDevice(const QString &travelerName,
                                           const QString &inviteCode,
                                           const QString &label,
                                           const QString &platform,
                                           const QString &serverUrlOverride,
                                           std::function<void(const Registration &, const QString &)> done)
{
    if (m_inFlight)
        return;

    const QString effectiveBase = !serverUrlOverride.trimmed().isEmpty()
        ? serverUrlOverride.trimmed()
        : m_baseUrl.trimmed();
    if (effectiveBase.isEmpty()) {
        fail(QStringLiteral("no server address"), done);
        return;
    }

    const QString actualCode = inviteCode.trimmed();
    if (actualCode.isEmpty()) {
        fail(QStringLiteral("no invite code provided"), done);
        return;
    }

    m_lastError.clear();
    m_inFlight = true;
    m_done = std::move(done);

    const QString trimmedName = travelerName.trimmed();
    QJsonObject body;
    body.insert(QStringLiteral("code"), actualCode);
    if (!trimmedName.isEmpty())
        body.insert(QStringLiteral("name"), trimmedName);
    if (!label.isEmpty())
        body.insert(QStringLiteral("label"), label);
    if (!platform.isEmpty())
        body.insert(QStringLiteral("platform"), platform);

    QUrl url(effectiveBase);
    url.setPath(QString(kRegisterPath));
    m_router.post(url, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact),
                  [this, trimmedName](ArtworkReply reply) { finish(reply, trimmedName); });
}

void DeviceRegisterChannel::finish(const ArtworkReply &reply, const QString &requestedName)
{
    m_inFlight = false;

    Registration registration;
    if (reply.status != 200) {
        QString detail = reply.error;
        if (detail.isEmpty())
            detail = messageFromBody(reply.body);
        m_lastError = detail.isEmpty()
            ? QStringLiteral("the server answered %1").arg(reply.status)
            : detail;
    } else {
        const QJsonObject answer = QJsonDocument::fromJson(reply.body).object();
        registration.deviceId = answer.value(QStringLiteral("device")).toString();
        registration.userId = answer.value(QStringLiteral("user")).toString();
        registration.homeScopeId = answer.value(QStringLiteral("home_scope")).toString();
        registration.token = answer.value(QStringLiteral("token")).toString();
        registration.displayName = answer.value(QStringLiteral("name")).toString().trimmed();
        if (registration.displayName.isEmpty())
            registration.displayName = answer.value(QStringLiteral("display_name")).toString().trimmed();
        if (registration.displayName.isEmpty())
            registration.displayName = requestedName;
        if (registration.deviceId.isEmpty() || registration.userId.isEmpty()) {
            registration = {};
            m_lastError = QStringLiteral("invalid response format");
        }
    }

    auto done = std::move(m_done);
    if (done)
        done(registration, m_lastError);
}
