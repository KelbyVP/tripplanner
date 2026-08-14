#include "ArtworkChannel.h"

#include "ArtworkCache.h"
#include "ArtworkPipelineLog.h"
#include "ArtworkTransport.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QUrl>
#include <QUrlQuery>

namespace {

const QString kIdle = QStringLiteral("idle");
const QString kChecking = QStringLiteral("checking");
const QString kRequesting = QStringLiteral("requesting");
const QString kReady = QStringLiteral("ready");
const QString kOffline = QStringLiteral("offline");
const QString kFailed = QStringLiteral("failed");
const QString kPostcard = QStringLiteral("postcard");

QString slugPart(const QString &value)
{
    const QString lowered = value.toLower().normalized(QString::NormalizationForm_D);
    QString out;
    bool dash = false;
    for (const QChar ch : lowered) {
        const QChar::Category cat = ch.category();
        if (cat == QChar::Mark_NonSpacing || cat == QChar::Mark_SpacingCombining
            || cat == QChar::Mark_Enclosing) {
            continue;
        }
        const ushort u = ch.unicode();
        const bool alnum = (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9');
        if (alnum) {
            out += ch;
            dash = false;
        } else if (!out.isEmpty() && !dash) {
            out += QLatin1Char('-');
            dash = true;
        }
    }
    if (out.endsWith(QLatin1Char('-')))
        out.chop(1);
    return out;
}

QString quoteFilter(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QJsonObject objectOf(const ArtworkReply &reply)
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

QJsonArray itemsOf(const ArtworkReply &reply)
{
    return objectOf(reply).value(QStringLiteral("items")).toArray();
}

QString imageName(const QJsonObject &row)
{
    const QJsonValue img = row.value(QStringLiteral("image"));
    if (img.isString())
        return img.toString();
    if (img.isArray() && !img.toArray().isEmpty())
        return img.toArray().at(0).toString();
    if (img.isObject())
        return img.toObject().value(QStringLiteral("name")).toString();
    return {};
}

bool isLive(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    if (status != QStringLiteral("approved") && status != QStringLiteral("published"))
        return false;
    return !imageName(row).isEmpty();
}

bool isInFlight(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    if (status == QStringLiteral("requested")
        || status == QStringLiteral("generating")
        || status == QStringLiteral("review")) {
        return true;
    }
    if ((status == QStringLiteral("approved") || status == QStringLiteral("published"))
        && imageName(row).isEmpty()) {
        return true;
    }
    return false;
}

bool isTerminal(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    return status == QStringLiteral("failed")
        || status == QStringLiteral("rejected")
        || status == QStringLiteral("superseded");
}

void scanRows(const QJsonArray &items, QJsonObject *live, QJsonObject *inFlight,
              QJsonObject *terminal)
{
    for (const QJsonValue &value : items) {
        const QJsonObject row = value.toObject();
        if (live && live->isEmpty() && isLive(row))
            *live = row;
        if (inFlight && inFlight->isEmpty() && isInFlight(row))
            *inFlight = row;
        if (terminal && terminal->isEmpty() && isTerminal(row))
            *terminal = row;
    }
}

void logStep(const QString &step, const QString &detail = QString())
{
    ArtworkPipelineLog::instance().write(step, detail);
}

void logListResult(const ArtworkReply &reply)
{
    const QJsonArray items = itemsOf(reply);
    QJsonObject live;
    QJsonObject inFlight;
    scanRows(items, &live, &inFlight, nullptr);
    logStep(QStringLiteral("list GET"),
            QStringLiteral("status=%1 items=%2 live=%3 inflight=%4")
                .arg(reply.status)
                .arg(items.size())
                .arg(live.isEmpty() ? 0 : 1)
                .arg(inFlight.isEmpty() ? 0 : 1));
}

} // namespace

ArtworkTransport::~ArtworkTransport() = default;

ArtworkChannel::ArtworkChannel(ArtworkTransport &transport)
    : m_transport(transport)
{
}

ArtworkTransport &ArtworkChannel::transport() const
{
    return m_transport;
}

void ArtworkChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url.trimmed();
}

void ArtworkChannel::setEmail(const QString &email)
{
    m_email = email.trimmed();
}

void ArtworkChannel::setPassword(const QString &password)
{
    m_password = password;
}

void ArtworkChannel::setPortTitle(const QString &title)
{
    m_portTitle = title;
    const int comma = title.lastIndexOf(QLatin1Char(','));
    if (comma < 0) {
        m_portName = title.trimmed();
        m_country.clear();
    } else {
        m_portName = title.left(comma).trimmed();
        m_country = title.mid(comma + 1).trimmed();
    }
}

void ArtworkChannel::setCacheRoot(const QString &path)
{
    m_cacheRoot = path;
}

void ArtworkChannel::setPollIntervalMs(int ms)
{
    m_pollIntervalMs = ms;
}

int ArtworkChannel::pollIntervalMs() const
{
    return m_pollIntervalMs;
}

void ArtworkChannel::setPollTimeoutMs(int ms)
{
    m_pollTimeoutMs = ms;
}

void ArtworkChannel::ensurePostcard()
{
    m_lastError.clear();
    m_cachedFileUrl.clear();
    m_dayId.clear();
    m_dayScope.clear();
    m_subjectKey.clear();
    endPoll();

    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        m_state = kIdle;
        return;
    }
    // Sea titles have no country. A missing port name is the idle case.
    if (m_portName.trimmed().isEmpty()) {
        m_state = kIdle;
        return;
    }

    m_state = kChecking;
    m_subjectKey = QStringLiteral("days:") + slugPart(m_country) + QLatin1Char('/')
        + slugPart(m_portName);
    qInfo().noquote() << QStringLiteral("artwork-ensure") << m_subjectKey;
    logStep(QStringLiteral("ensure start"), m_subjectKey);

    if (m_token.isEmpty()) {
        const QUrl authUrl = [&]() {
            QUrl u(m_baseUrl);
            u.setPath(QStringLiteral("/api/collections/users/auth-with-password"));
            return u;
        }();
        QJsonObject body;
        body.insert(QStringLiteral("identity"),
                    m_email.isEmpty()
                        ? QStringLiteral("artwork-client@tripplanner.local")
                        : m_email);
        body.insert(QStringLiteral("password"), m_password);
        const ArtworkReply auth = m_transport.post(
            authUrl, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact));
        if (auth.status == 0) {
            m_state = kOffline;
            m_lastError = auth.error;
            return;
        }
        if (auth.status == 401) {
            m_token.clear();
            m_userId.clear();
            m_state = kFailed;
            m_lastError = QStringLiteral("login failed");
            return;
        }
        if (auth.status != 200) {
            m_token.clear();
            m_state = kFailed;
            m_lastError = QStringLiteral("login failed");
            return;
        }
        const QJsonObject rec = objectOf(auth);
        m_token = rec.value(QStringLiteral("token")).toString();
        m_userId = rec.value(QStringLiteral("record")).toObject()
                       .value(QStringLiteral("id")).toString();
        if (m_token.isEmpty()) {
            m_state = kFailed;
            m_lastError = QStringLiteral("login failed");
            return;
        }
    }

    QUrlQuery daysQuery;
    daysQuery.addQueryItem(
        QStringLiteral("filter"),
        QStringLiteral("country = ") + quoteFilter(m_country)
            + QStringLiteral(" && port_name = ") + quoteFilter(m_portName));
    daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    QUrl daysUrl(m_baseUrl);
    daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
    daysUrl.setQuery(daysQuery);
    const ArtworkReply days = m_transport.get(daysUrl, m_token);
    if (days.status == 0) {
        m_state = kOffline;
        m_lastError = days.error;
        return;
    }
    if (days.status != 200) {
        m_state = kFailed;
        m_lastError = QStringLiteral("day lookup failed");
        return;
    }
    const QJsonArray dayItems = itemsOf(days);
    if (dayItems.isEmpty()) {
        m_state = kFailed;
        m_lastError = QStringLiteral("no day");
        return;
    }
    const QJsonObject day = dayItems.at(0).toObject();
    m_dayId = day.value(QStringLiteral("id")).toString();
    m_dayScope = day.value(QStringLiteral("scope")).toString();

    const ArtworkReply arts = listArtworks();
    logListResult(arts);
    if (arts.status == 0) {
        m_state = kOffline;
        m_lastError = arts.error;
        logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        return;
    }
    if (arts.status != 200) {
        m_state = kFailed;
        m_lastError = QStringLiteral("artwork lookup failed");
        logStep(QStringLiteral("fail"), m_lastError);
        return;
    }

    QJsonObject live;
    QJsonObject inFlight;
    scanRows(itemsOf(arts), &live, &inFlight, nullptr);

    if (!live.isEmpty()) {
        logStep(QStringLiteral("skip-live"), m_subjectKey);
        applyLiveRow(live);
        return;
    }

    if (!inFlight.isEmpty()) {
        beginPoll();
        return;
    }

    createRequested();
}

void ArtworkChannel::tick()
{
    if (!m_polling)
        return;

    logStep(QStringLiteral("poll tick"), m_subjectKey);
    const ArtworkReply arts = listArtworks();
    logListResult(arts);
    if (arts.status == 0) {
        endPoll();
        m_state = kOffline;
        m_lastError = arts.error;
        logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        return;
    }
    if (arts.status != 200) {
        endPoll();
        m_state = kFailed;
        m_lastError = QStringLiteral("artwork lookup failed");
        logStep(QStringLiteral("fail"), m_lastError);
        return;
    }

    QJsonObject live;
    QJsonObject inFlight;
    QJsonObject terminal;
    scanRows(itemsOf(arts), &live, &inFlight, &terminal);

    if (!live.isEmpty()) {
        logStep(QStringLiteral("skip-live"), m_subjectKey);
        applyLiveRow(live);
        return;
    }
    if (inFlight.isEmpty() && !terminal.isEmpty()) {
        endPoll();
        m_state = kFailed;
        m_lastError = QStringLiteral("artwork failed");
        logStep(QStringLiteral("fail"), m_lastError);
        return;
    }

    m_pollElapsedMs += m_pollIntervalMs;
    if (m_pollElapsedMs >= m_pollTimeoutMs) {
        endPoll();
        m_state = kFailed;
        m_lastError = QStringLiteral("poll timeout");
        logStep(QStringLiteral("fail"), m_lastError);
        return;
    }
}

ArtworkReply ArtworkChannel::listArtworks()
{
    QUrlQuery artQuery;
    artQuery.addQueryItem(
        QStringLiteral("filter"),
        QStringLiteral("subject_key = ") + quoteFilter(m_subjectKey)
            + QStringLiteral(" && role = ") + quoteFilter(kPostcard));
    QUrl artUrl(m_baseUrl);
    artUrl.setPath(QStringLiteral("/api/collections/artworks/records"));
    artUrl.setQuery(artQuery);
    return m_transport.get(artUrl, m_token);
}

void ArtworkChannel::applyLiveRow(const QJsonObject &live)
{
    endPoll();
    if (!m_cacheRoot.isEmpty()) {
        ArtworkCache cache(m_cacheRoot);
        const QString sha = live.value(QStringLiteral("image_sha256")).toString();
        const QString fresh = cache.pathIfFresh(m_subjectKey, kPostcard, sha);
        if (!fresh.isEmpty()) {
            m_cachedFileUrl = ArtworkCache::fileUrl(fresh);
            m_state = kReady;
            logStep(QStringLiteral("cache write"), QDir::toNativeSeparators(fresh));
            logStep(QStringLiteral("ready"), m_subjectKey + QLatin1Char(' ') + m_cachedFileUrl);
            qInfo().noquote() << QStringLiteral("artwork-ready") << m_subjectKey
                              << m_cachedFileUrl;
            return;
        }
    }

    const QString file = imageName(live);
    const QString id = live.value(QStringLiteral("id")).toString();
    QUrl fileUrl(m_baseUrl);
    fileUrl.setPath(QStringLiteral("/api/files/artworks/") + id + QLatin1Char('/')
                    + file);
    QUrl tokenUrl(m_baseUrl);
    tokenUrl.setPath(QStringLiteral("/api/files/token"));
    const ArtworkReply tokenReply = m_transport.post(tokenUrl, m_token, QByteArrayLiteral("{}"));
    if (tokenReply.status == 200
        && !objectOf(tokenReply).value(QStringLiteral("token")).toString().isEmpty()) {
        const QString fileToken = objectOf(tokenReply).value(QStringLiteral("token")).toString();
        QUrlQuery query(fileUrl.query());
        query.addQueryItem(QStringLiteral("token"), fileToken);
        fileUrl.setQuery(query);
        logStep(QStringLiteral("token"), QStringLiteral("ok"));
    } else {
        logStep(QStringLiteral("token"), QStringLiteral("fail"));
    }
    const ArtworkReply dl = m_transport.get(fileUrl, m_token);
    logStep(QStringLiteral("download"),
            QStringLiteral("status=%1 bytes=%2").arg(dl.status).arg(dl.body.size()));
    if (dl.status == 0) {
        m_state = kOffline;
        m_lastError = dl.error;
        logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        return;
    }
    if (dl.status != 200 || dl.body.isEmpty()) {
        m_state = kFailed;
        m_lastError = QStringLiteral("download failed");
        logStep(QStringLiteral("fail"), m_lastError);
        return;
    }
    if (!m_cacheRoot.isEmpty()) {
        ArtworkCache cache(m_cacheRoot);
        const QString path = cache.write(
            m_subjectKey, kPostcard, dl.body,
            live.value(QStringLiteral("image_sha256")).toString(),
            id,
            live.value(QStringLiteral("width")).toInt(),
            live.value(QStringLiteral("height")).toInt());
        m_cachedFileUrl = ArtworkCache::fileUrl(path);
        if (!path.isEmpty())
            logStep(QStringLiteral("cache write"), QDir::toNativeSeparators(path));
    }
    m_state = kReady;
    logStep(QStringLiteral("ready"), m_subjectKey + QLatin1Char(' ') + m_cachedFileUrl);
    qInfo().noquote() << QStringLiteral("artwork-ready") << m_subjectKey
                      << m_cachedFileUrl;
}

void ArtworkChannel::beginPoll()
{
    m_polling = true;
    m_pollElapsedMs = 0;
    m_state = kRequesting;
}

void ArtworkChannel::endPoll()
{
    m_polling = false;
    m_pollElapsedMs = 0;
}

void ArtworkChannel::createRequested()
{
    m_state = kRequesting;
    QJsonObject body;
    body.insert(QStringLiteral("scope"), m_dayScope);
    body.insert(QStringLiteral("created_by"), m_userId);
    body.insert(QStringLiteral("subject_collection"), QStringLiteral("days"));
    body.insert(QStringLiteral("subject_id"), m_dayId);
    body.insert(QStringLiteral("role"), kPostcard);
    body.insert(QStringLiteral("status"), QStringLiteral("requested"));

    QUrl createUrl(m_baseUrl);
    createUrl.setPath(QStringLiteral("/api/collections/artworks/records"));
    const ArtworkReply created = m_transport.post(
        createUrl, m_token, QJsonDocument(body).toJson(QJsonDocument::Compact));
    logStep(QStringLiteral("POST requested"), m_subjectKey);

    if (created.status == 0) {
        m_state = kOffline;
        m_lastError = created.error;
        return;
    }
    if (uniqueConflict(created)) {
        const ArtworkReply again = listArtworks();
        if (again.status == 0) {
            m_state = kOffline;
            m_lastError = again.error;
            return;
        }
        if (again.status != 200) {
            m_state = kFailed;
            m_lastError = QStringLiteral("artwork lookup failed");
            return;
        }
        QJsonObject live;
        QJsonObject inFlight;
        scanRows(itemsOf(again), &live, &inFlight, nullptr);
        if (!live.isEmpty()) {
            applyLiveRow(live);
            return;
        }
        if (!inFlight.isEmpty()) {
            beginPoll();
            return;
        }
        m_state = kFailed;
        m_lastError = QStringLiteral("create conflict");
        return;
    }
    if (created.status != 200 && created.status != 201) {
        m_state = kFailed;
        m_lastError = QStringLiteral("create failed");
        return;
    }
    beginPoll();
}

bool ArtworkChannel::uniqueConflict(const ArtworkReply &reply)
{
    if (reply.status != 400)
        return false;
    return reply.body.contains("validation_not_unique");
}

QString ArtworkChannel::artworkState() const
{
    return m_state;
}

QString ArtworkChannel::cachedFileUrl() const
{
    return m_cachedFileUrl;
}

QString ArtworkChannel::lastError() const
{
    return m_lastError;
}

QString ArtworkChannel::password() const
{
    return m_password;
}

QString ArtworkChannel::token() const
{
    return m_token;
}

QString ArtworkChannel::country() const
{
    return m_country;
}

QString ArtworkChannel::portName() const
{
    return m_portName;
}

QString ArtworkChannel::dayId() const
{
    return m_dayId;
}

QString ArtworkChannel::dayScope() const
{
    return m_dayScope;
}

QString ArtworkChannel::subjectKey() const
{
    return m_subjectKey;
}
