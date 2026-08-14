#include "CaptionChannel.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>

namespace {

const QString kIdle = QStringLiteral("idle");
const QString kChecking = QStringLiteral("checking");
const QString kRequesting = QStringLiteral("requesting");
const QString kReady = QStringLiteral("ready");
const QString kOffline = QStringLiteral("offline");
const QString kFailed = QStringLiteral("failed");
const QString kHero = QStringLiteral("hero");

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

QString rowText(const QJsonObject &row)
{
    return row.value(QStringLiteral("text")).toString().trimmed();
}

bool isInFlight(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    return status == QStringLiteral("requested")
        || status == QStringLiteral("generating")
        || status == QStringLiteral("review");
}

bool isTerminal(const QJsonObject &row)
{
    const QString status = row.value(QStringLiteral("status")).toString();
    return status == QStringLiteral("failed")
        || status == QStringLiteral("rejected")
        || status == QStringLiteral("superseded");
}

void scanRows(const QJsonArray &items, QJsonObject *approved, QJsonObject *published,
              QJsonObject *inFlight, QJsonObject *terminal)
{
    for (const QJsonValue &value : items) {
        const QJsonObject row = value.toObject();
        const QString status = row.value(QStringLiteral("status")).toString();
        if (approved && approved->isEmpty() && status == QStringLiteral("approved")
            && !rowText(row).isEmpty()) {
            *approved = row;
        }
        if (published && published->isEmpty() && status == QStringLiteral("published")
            && !rowText(row).isEmpty()) {
            *published = row;
        }
        if (inFlight && inFlight->isEmpty() && isInFlight(row))
            *inFlight = row;
        if (terminal && terminal->isEmpty() && isTerminal(row))
            *terminal = row;
    }
}

QJsonObject pickLive(const QJsonArray &items)
{
    QJsonObject approved;
    QJsonObject published;
    scanRows(items, &approved, &published, nullptr, nullptr);
    if (!approved.isEmpty())
        return approved;
    return published;
}

QString cacheFile(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("last-good.json"));
}

} // namespace

CaptionChannel::CaptionChannel(ArtworkTransport &transport)
    : m_transport(transport)
{
}

ArtworkTransport &CaptionChannel::transport() const
{
    return m_transport;
}

void CaptionChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url;
}

void CaptionChannel::setEmail(const QString &email)
{
    m_email = email;
}

void CaptionChannel::setPassword(const QString &password)
{
    m_password = password;
}

void CaptionChannel::setCacheRoot(const QString &path)
{
    m_cacheRoot = path;
}

void CaptionChannel::setVisibleDate(const QDate &date)
{
    m_visibleDate = date;
}

void CaptionChannel::setPollIntervalMs(int ms)
{
    m_pollIntervalMs = ms;
}

int CaptionChannel::pollIntervalMs() const
{
    return m_pollIntervalMs;
}

void CaptionChannel::setPollTimeoutMs(int ms)
{
    m_pollTimeoutMs = ms;
}

void CaptionChannel::loadCachedText()
{
    if (m_subjectKey.isEmpty() || m_cacheRoot.isEmpty())
        return;
    QFile f(cacheFile(m_cacheRoot));
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
    const QString text = obj.value(m_subjectKey).toString().trimmed();
    if (!text.isEmpty())
        m_cachedText = text;
}

void CaptionChannel::persistCachedText()
{
    if (m_subjectKey.isEmpty() || m_cacheRoot.isEmpty() || m_cachedText.isEmpty())
        return;
    QDir().mkpath(m_cacheRoot);
    QJsonObject obj;
    QFile f(cacheFile(m_cacheRoot));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isObject())
            obj = doc.object();
        f.close();
    }
    obj.insert(m_subjectKey, m_cachedText);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void CaptionChannel::ensureHeroCaption()
{
    m_lastError.clear();
    m_dayId.clear();
    m_dayScope.clear();
    endPoll();

    if (!m_visibleDate.isValid()) {
        m_state = kIdle;
        return;
    }
    m_subjectKey = QStringLiteral("days:") + m_visibleDate.toString(QStringLiteral("yyyy-MM-dd"));
    if (m_cachedText.isEmpty())
        loadCachedText();

    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        m_state = kIdle;
        return;
    }

    m_state = kChecking;

    if (m_token.isEmpty()) {
        QUrl authUrl(m_baseUrl);
        authUrl.setPath(QStringLiteral("/api/collections/users/auth-with-password"));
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
        if (auth.status != 200) {
            m_token.clear();
            m_userId.clear();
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

    const QString dateIso = m_visibleDate.toString(QStringLiteral("yyyy-MM-dd"));
    QUrlQuery daysQuery;
    daysQuery.addQueryItem(QStringLiteral("filter"),
                           QStringLiteral("date ~ ") + quoteFilter(dateIso));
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

    const ArtworkReply caps = listCaptions();
    if (caps.status == 0) {
        m_state = kOffline;
        m_lastError = caps.error;
        return;
    }
    if (caps.status != 200) {
        m_state = kFailed;
        m_lastError = QStringLiteral("caption lookup failed");
        return;
    }

    const QJsonArray items = itemsOf(caps);
    const QJsonObject live = pickLive(items);
    if (!live.isEmpty()) {
        applyLiveRow(live);
        return;
    }

    QJsonObject inFlight;
    scanRows(items, nullptr, nullptr, &inFlight, nullptr);
    if (!inFlight.isEmpty()) {
        beginPoll();
        return;
    }

    createRequested();
}

void CaptionChannel::tick()
{
    if (!m_polling)
        return;

    const ArtworkReply caps = listCaptions();
    if (caps.status == 0) {
        endPoll();
        m_state = kOffline;
        m_lastError = caps.error;
        return;
    }
    if (caps.status != 200) {
        endPoll();
        m_state = kFailed;
        m_lastError = QStringLiteral("caption lookup failed");
        return;
    }

    const QJsonArray items = itemsOf(caps);
    const QJsonObject live = pickLive(items);
    if (!live.isEmpty()) {
        applyLiveRow(live);
        return;
    }
    QJsonObject inFlight;
    QJsonObject terminal;
    scanRows(items, nullptr, nullptr, &inFlight, &terminal);
    if (inFlight.isEmpty() && !terminal.isEmpty()) {
        endPoll();
        m_state = kFailed;
        m_lastError = QStringLiteral("caption failed");
        return;
    }

    m_pollElapsedMs += m_pollIntervalMs;
    if (m_pollElapsedMs >= m_pollTimeoutMs) {
        endPoll();
        m_state = kFailed;
        m_lastError = QStringLiteral("poll timeout");
        return;
    }
}

ArtworkReply CaptionChannel::listCaptions()
{
    QUrlQuery query;
    query.addQueryItem(
        QStringLiteral("filter"),
        QStringLiteral("subject_key = ") + quoteFilter(m_subjectKey)
            + QStringLiteral(" && role = ") + quoteFilter(kHero));
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/captions/records"));
    url.setQuery(query);
    return m_transport.get(url, m_token);
}

void CaptionChannel::applyLiveRow(const QJsonObject &live)
{
    endPoll();
    const QString text = rowText(live);
    if (text.isEmpty())
        return;
    m_cachedText = text;
    persistCachedText();
    m_state = kReady;
}

void CaptionChannel::beginPoll()
{
    m_polling = true;
    m_pollElapsedMs = 0;
    m_state = kRequesting;
}

void CaptionChannel::endPoll()
{
    m_polling = false;
    m_pollElapsedMs = 0;
}

void CaptionChannel::createRequested()
{
    m_state = kRequesting;
    QJsonObject body;
    body.insert(QStringLiteral("scope"), m_dayScope);
    body.insert(QStringLiteral("created_by"), m_userId);
    body.insert(QStringLiteral("subject_collection"), QStringLiteral("days"));
    body.insert(QStringLiteral("subject_id"), m_dayId);
    body.insert(QStringLiteral("role"), kHero);
    body.insert(QStringLiteral("status"), QStringLiteral("requested"));

    QUrl createUrl(m_baseUrl);
    createUrl.setPath(QStringLiteral("/api/collections/captions/records"));
    const ArtworkReply created = m_transport.post(
        createUrl, m_token, QJsonDocument(body).toJson(QJsonDocument::Compact));

    if (created.status == 0) {
        m_state = kOffline;
        m_lastError = created.error;
        return;
    }
    if (uniqueConflict(created)) {
        const ArtworkReply again = listCaptions();
        if (again.status == 0) {
            m_state = kOffline;
            m_lastError = again.error;
            return;
        }
        if (again.status != 200) {
            m_state = kFailed;
            m_lastError = QStringLiteral("caption lookup failed");
            return;
        }
        const QJsonObject live = pickLive(itemsOf(again));
        if (!live.isEmpty()) {
            applyLiveRow(live);
            return;
        }
        QJsonObject inFlight;
        scanRows(itemsOf(again), nullptr, nullptr, &inFlight, nullptr);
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

bool CaptionChannel::uniqueConflict(const ArtworkReply &reply)
{
    if (reply.status != 400)
        return false;
    return reply.body.contains("validation_not_unique");
}

QString CaptionChannel::captionState() const
{
    return m_state;
}

QString CaptionChannel::cachedText() const
{
    return m_cachedText;
}

QString CaptionChannel::lastError() const
{
    return m_lastError;
}

QString CaptionChannel::token() const
{
    return m_token;
}

QString CaptionChannel::subjectKey() const
{
    return m_subjectKey;
}

QString CaptionChannel::dayId() const
{
    return m_dayId;
}
