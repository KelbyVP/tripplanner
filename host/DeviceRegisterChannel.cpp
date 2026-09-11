#include "DeviceRegisterChannel.h"
#include "IAssetTransport.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QUrl>
#include <cstdlib>

namespace {
const QLatin1StringView kRegisterPath("/api/tp/register");
}

DeviceRegisterChannel::DeviceRegisterChannel(IAssetTransport &transport,
                                             std::function<void()> onRegistered)
    : m_router(transport)
    , m_onRegistered(std::move(onRegistered))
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

void DeviceRegisterChannel::registerDevice(const QString &code, const QString &label, const QString &platform)
{
    if (m_inFlight)
        return;

    if (m_baseUrl.trimmed().isEmpty()) {
        m_lastError = QStringLiteral("no server address");
        return;
    }

    QString actualCode = code.trimmed();
    if (actualCode.isEmpty())
        actualCode = QString::fromLocal8Bit(qgetenv("TP_INVITE_CODE")).trimmed();

    if (actualCode.isEmpty()) {
        m_lastError = QStringLiteral("no invite code provided");
        return;
    }

    m_lastError.clear();
    m_inFlight = true;

    QJsonObject body;
    body.insert(QStringLiteral("code"), actualCode);
    if (!label.isEmpty())
        body.insert(QStringLiteral("label"), label);
    if (!platform.isEmpty())
        body.insert(QStringLiteral("platform"), platform);

    QUrl url(m_baseUrl);
    url.setPath(QString(kRegisterPath));
    m_router.post(url, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact),
                  [this](ArtworkReply reply) {
                      finish(reply);
                  });
}

void DeviceRegisterChannel::finish(const ArtworkReply &reply)
{
    m_inFlight = false;

    if (reply.status != 200) {
        m_lastError = reply.error.isEmpty()
            ? QStringLiteral("the server answered %1").arg(reply.status)
            : reply.error;
        return;
    }

    const QJsonObject answer = QJsonDocument::fromJson(reply.body).object();
    const QString deviceId = answer.value(QStringLiteral("device")).toString();
    const QString userId = answer.value(QStringLiteral("user")).toString();

    if (deviceId.isEmpty() || userId.isEmpty()) {
        m_lastError = QStringLiteral("invalid response format");
        return;
    }

    QSettings settings;
    settings.setValue(QStringLiteral("tp_device_id"), deviceId);
    settings.setValue(QStringLiteral("tp_user_id"), userId);
    settings.sync();

    if (m_onRegistered)
        m_onRegistered();
}
