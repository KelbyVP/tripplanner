#include "PushTokenChannel.h"

#include "AssetAuthenticator.h"
#include "OnboardingService.h"
#include "SyncPushChannel.h"
#include "sync/WriteProject.h"
#include "sync/WriteQueue.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QUrl>
#include <mutex>

namespace {

const QLatin1StringView kPushPath("/api/tp/sync/push");

std::mutex &tokenMutex()
{
    static std::mutex m;
    return m;
}

QString &jniTokenStorage()
{
    static QString s;
    return s;
}

QString defaultPlatformName()
{
#if defined(Q_OS_ANDROID)
    return QStringLiteral("android");
#elif defined(Q_OS_WIN)
    return QStringLiteral("desktop");
#else
    return QStringLiteral("other");
#endif
}

} // namespace

void PushTokenChannel::setSuppliedToken(const QString &token)
{
    std::lock_guard<std::mutex> lock(tokenMutex());
    jniTokenStorage() = token.trimmed();
}

QString PushTokenChannel::suppliedToken()
{
    std::lock_guard<std::mutex> lock(tokenMutex());
    return jniTokenStorage();
}

QString PushTokenChannel::recordIdForDevice(const QString &deviceId)
{
    const QByteArray digest = QCryptographicHash::hash(
        deviceId.trimmed().toUtf8(), QCryptographicHash::Sha256).toHex();
    // 15 lowercase alphanumeric characters (`^[a-z0-9]{15}$`) for PocketBase.
    return QStringLiteral("ptk") + QString::fromLatin1(digest.left(12)).toLower();
}

PushTokenChannel::PushTokenChannel(IAssetTransport &transport,
                                   std::function<QString()> bearer)
    : m_router(transport)
    , m_bearer(std::move(bearer))
    , m_platform(defaultPlatformName())
{
    m_router.setDeviceIdProvider([this]() {
        return !m_deviceId.isEmpty() ? m_deviceId : OnboardingService::storedDeviceId();
    });
    m_router.setUnauthorizedRefreshHandler(
        [this](const QString &failedBearer,
               std::function<void(const QString &freshBearer)> done) {
            AssetAuthenticator::refreshBearer(
                m_router, m_baseUrl, failedBearer,
                [done = std::move(done)](const QString &newToken, const QString &,
                                         int status, const QString &) {
                    if (done)
                        done(status == 200 ? newToken : QString());
                });
        });
}

void PushTokenChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url.trimmed();
}

void PushTokenChannel::setDeviceId(const QString &deviceId)
{
    m_deviceId = deviceId.trimmed();
    m_router.setDeviceId(m_deviceId);
}

void PushTokenChannel::setScopeId(const QString &scopeId)
{
    m_scopeId = scopeId.trimmed();
}

void PushTokenChannel::setPlatform(const QString &platform)
{
    const QString trimmed = platform.trimmed();
    if (!trimmed.isEmpty())
        m_platform = trimmed;
}

void PushTokenChannel::setBearerProvider(std::function<QString()> bearer)
{
    m_bearer = std::move(bearer);
}

void PushTokenChannel::setWriteQueue(WriteQueue *queue, SyncPushChannel *push)
{
    m_queue = queue;
    m_push = push;
}

void PushTokenChannel::registerFromEnvironment(
    std::function<void(bool ok, const QString &error)> done)
{
    QString token = suppliedToken();
    if (token.isEmpty())
        token = qEnvironmentVariable("TP_FCM_TOKEN").trimmed();
    if (token.isEmpty()) {
        if (done)
            done(false, QStringLiteral("no FCM token available"));
        return;
    }
    registerToken(token, std::move(done));
}

void PushTokenChannel::registerToken(
    const QString &fcmToken,
    std::function<void(bool ok, const QString &error)> done)
{
    const QString token = fcmToken.trimmed();
    if (token.isEmpty()) {
        m_lastError = QStringLiteral("empty push token");
        if (done)
            done(false, m_lastError);
        return;
    }

    const QString devId = !m_deviceId.isEmpty()
        ? m_deviceId
        : OnboardingService::storedDeviceId();
    if (devId.isEmpty()) {
        m_lastError = QStringLiteral("no registered device id");
        if (done)
            done(false, m_lastError);
        return;
    }

    QString scope = m_scopeId;
    if (scope.isEmpty()) {
        const QSettings settings;
        scope = settings.value(QStringLiteral("tp_home_scope_id")).toString().trimmed();
    }
    if (scope.isEmpty()) {
        m_lastError = QStringLiteral("no home scope for push token");
        if (done)
            done(false, m_lastError);
        return;
    }

    if (m_lastRegisteredToken == token && m_knownRev > 0) {
        if (done)
            done(true, {});
        return;
    }

    const QString recordId = recordIdForDevice(devId);
    const QString nowIso = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);

    if (m_queue && m_knownRev > 0) {
        QJsonObject baseRow;
        baseRow.insert(QStringLiteral("id"), recordId);
        baseRow.insert(QStringLiteral("rev"), m_knownRev);
        baseRow.insert(QStringLiteral("token"), m_lastRegisteredToken);
        const QString writeId = m_queue->enqueue(
            WriteProject::writeFor(QStringLiteral("push_tokens"), baseRow,
                                   QStringLiteral("token"), QJsonValue(token)),
            nowIso);
        if (!writeId.isEmpty()) {
            m_lastRegisteredToken = token;
            m_lastError.clear();
            if (m_push)
                m_push->flush();
            if (done)
                done(true, {});
            return;
        }
    }

    if (m_baseUrl.isEmpty()) {
        m_lastError = QStringLiteral("no server address");
        if (done)
            done(false, m_lastError);
        return;
    }

    const QString bearer = m_bearer ? m_bearer().trimmed() : OnboardingService::storedAuthToken();
    if (bearer.isEmpty()) {
        m_lastError = QStringLiteral("not signed in");
        if (done)
            done(false, m_lastError);
        return;
    }

    if (m_inFlight) {
        if (done)
            done(false, QStringLiteral("push token registration already in flight"));
        return;
    }

    auto makeField = [](const QJsonValue &baseVal, const QJsonValue &nextVal) {
        QJsonObject f;
        f.insert(QStringLiteral("base"), baseVal);
        f.insert(QStringLiteral("value"), nextVal);
        return f;
    };

    QJsonObject changed;
    const QJsonValue prevTok = m_lastRegisteredToken.isEmpty()
        ? QJsonValue(QJsonValue::Null)
        : QJsonValue(m_lastRegisteredToken);
    changed.insert(QStringLiteral("token"), makeField(prevTok, token));
    if (m_knownRev == 0) {
        changed.insert(QStringLiteral("scope"), makeField(QJsonValue::Null, scope));
        changed.insert(QStringLiteral("device"), makeField(QJsonValue::Null, devId));
        changed.insert(QStringLiteral("platform"), makeField(QJsonValue::Null, m_platform));
    }

    QJsonObject envelope;
    envelope.insert(QStringLiteral("uuid"), recordId);
    envelope.insert(QStringLiteral("scope"), scope);
    envelope.insert(QStringLiteral("device_id"), devId);
    envelope.insert(QStringLiteral("base_rev"), m_knownRev);
    envelope.insert(QStringLiteral("updated_at"), nowIso);
    envelope.insert(QStringLiteral("changed"), changed);

    QJsonObject body;
    body.insert(QStringLiteral("collection"), QStringLiteral("push_tokens"));
    body.insert(QStringLiteral("rows"), QJsonArray{envelope});

    QUrl url(m_baseUrl);
    url.setPath(QString(kPushPath));
    m_inFlight = true;
    m_router.post(
        url, bearer, QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this, token, done](const ArtworkReply &reply) {
            m_inFlight = false;
            if (reply.status != 200) {
                m_lastError = reply.error.isEmpty()
                    ? QStringLiteral("HTTP %1").arg(reply.status)
                    : reply.error;
                if (done)
                    done(false, m_lastError);
                return;
            }
            const QJsonObject ans = QJsonDocument::fromJson(reply.body).object();
            const QJsonArray results = ans.value(QStringLiteral("results")).toArray();
            if (results.isEmpty()) {
                m_lastError = QStringLiteral("empty push_tokens response");
                if (done)
                    done(false, m_lastError);
                return;
            }
            const QJsonObject first = results.first().toObject();
            const QString outcome = first.value(QStringLiteral("outcome")).toString();
            if (outcome == QLatin1String("forbidden") || outcome == QLatin1String("missing")) {
                m_lastError = QStringLiteral("push_tokens refused: ") + outcome;
                if (done)
                    done(false, m_lastError);
                return;
            }
            const int serverRev = first.value(QStringLiteral("rev")).toInt(m_knownRev + 1);
            m_knownRev = serverRev > 0 ? serverRev : 1;
            m_lastRegisteredToken = token;
            m_lastError.clear();
            if (done)
                done(true, {});
        });
}
