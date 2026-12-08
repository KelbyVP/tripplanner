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
    : m_router(transport)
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
    if (m_inFlight)
        return;

    if (m_baseUrl.trimmed().isEmpty()) {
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

    QJsonObject body;
    body.insert(QStringLiteral("code"), actualCode);
    if (!label.isEmpty())
        body.insert(QStringLiteral("label"), label);
    if (!platform.isEmpty())
        body.insert(QStringLiteral("platform"), platform);

    QUrl url(m_baseUrl);
    url.setPath(QString(kRegisterPath));
    m_router.post(url, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact),
                  [this](ArtworkReply reply) { finish(reply); });
}

void DeviceRegisterChannel::finish(const ArtworkReply &reply)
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
        if (registration.deviceId.isEmpty() || registration.userId.isEmpty()) {
            registration = {};
            m_lastError = QStringLiteral("invalid response format");
        }
    }

    auto done = std::move(m_done);
    if (done)
        done(registration, m_lastError);
}
