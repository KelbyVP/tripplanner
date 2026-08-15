#include "ArtworkChannel.h"

#include "ArtworkCache.h"
#include "ArtworkPipelineLog.h"
#include "ArtworkTransport.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QUrl>
#include <QUrlQuery>

namespace {

const QString kIdle = QStringLiteral("idle");
const QString kChecking = QStringLiteral("checking");
const QString kFailed = QStringLiteral("failed");
const QString kOffline = QStringLiteral("offline");
const QString kPostcard = QStringLiteral("postcard");

QJsonObject objectOf(const ArtworkReply &reply)
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

QJsonArray itemsOf(const ArtworkReply &reply)
{
    return objectOf(reply).value(QStringLiteral("items")).toArray();
}

void logStep(const QString &step, const QString &detail = QString())
{
    ArtworkPipelineLog::instance().write(step, detail);
}

QJsonObject matchOccasion(const QJsonArray &items, const QString &start, const QString &label)
{
    if (!label.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            const QString rowLabel = row.value(QStringLiteral("label")).toString();
            if (rowLabel.compare(label, Qt::CaseInsensitive) == 0
                || ArtworkEnsure::slugPart(rowLabel) == ArtworkEnsure::slugPart(label)) {
                return row;
            }
        }
        return {};
    }
    if (!start.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            if (row.value(QStringLiteral("start")).toString() == start)
                return row;
        }
    }
    return {};
}

} // namespace

ArtworkTransport::~ArtworkTransport() = default;

ArtworkChannel::ArtworkChannel(ArtworkTransport &transport)
    : m_transport(transport)
    , m_ensure({
          &m_transport,
          &m_baseUrl,
          &m_token,
          &m_userId,
          &m_cacheRoot,
          &m_pollIntervalMs,
          &m_pollTimeoutMs,
          &m_cachedByKey,
          &m_cachedFileUrl,
          &m_state,
          &m_lastError,
          &m_subjectKey,
          &m_subjectId,
          &m_subjectCollection,
          &m_role,
          &m_dayScope,
      })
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

void ArtworkChannel::setVisibleDate(const QDate &date)
{
    m_visibleDate = date;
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

bool ArtworkChannel::authenticate(bool affectHero)
{
    if (!m_token.isEmpty())
        return true;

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
        if (affectHero) {
            m_state = kOffline;
            m_lastError = auth.error;
        }
        return false;
    }
    if (auth.status == 401) {
        m_token.clear();
        m_userId.clear();
        if (affectHero) {
            m_state = kFailed;
            m_lastError = QStringLiteral("login failed");
        }
        return false;
    }
    if (auth.status != 200) {
        m_token.clear();
        if (affectHero) {
            m_state = kFailed;
            m_lastError = QStringLiteral("login failed");
        }
        return false;
    }
    const QJsonObject rec = objectOf(auth);
    m_token = rec.value(QStringLiteral("token")).toString();
    m_userId = rec.value(QStringLiteral("record")).toObject()
                   .value(QStringLiteral("id")).toString();
    if (m_token.isEmpty()) {
        if (affectHero) {
            m_state = kFailed;
            m_lastError = QStringLiteral("login failed");
        }
        return false;
    }
    return true;
}

bool ArtworkChannel::lookupDay()
{
    QString filter = QStringLiteral("country = ") + ArtworkEnsure::quoteFilter(m_country)
        + QStringLiteral(" && port_name = ")
        + ArtworkEnsure::quoteFilter(m_portName);
    if (m_visibleDate.isValid()) {
        filter += QStringLiteral(" && date ~ ")
            + ArtworkEnsure::quoteFilter(
                m_visibleDate.toString(QStringLiteral("yyyy-MM-dd")));
    }
    QUrlQuery daysQuery;
    daysQuery.addQueryItem(QStringLiteral("filter"), filter);
    daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    QUrl daysUrl(m_baseUrl);
    daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
    daysUrl.setQuery(daysQuery);
    const ArtworkReply days = m_transport.get(daysUrl, m_token);
    if (days.status == 0) {
        m_state = kOffline;
        m_lastError = days.error;
        return false;
    }
    if (days.status != 200) {
        m_state = kFailed;
        m_lastError = QStringLiteral("day lookup failed");
        return false;
    }
    const QJsonArray dayItems = itemsOf(days);
    if (dayItems.isEmpty()) {
        m_state = kFailed;
        m_lastError = QStringLiteral("no day");
        return false;
    }
    const QJsonObject day = dayItems.at(0).toObject();
    m_dayId = day.value(QStringLiteral("id")).toString();
    m_dayScope = day.value(QStringLiteral("scope")).toString();
    return true;
}

QJsonObject ArtworkChannel::lookupOccasion(const QString &occasionId, const QString &dayId,
                                           const QString &start, const QString &label)
{
    if (!occasionId.trimmed().isEmpty()) {
        QJsonObject row;
        row.insert(QStringLiteral("id"), occasionId);
        row.insert(QStringLiteral("start"), start);
        row.insert(QStringLiteral("label"), label);
        return row;
    }
    if (dayId.trimmed().isEmpty() || m_baseUrl.isEmpty())
        return {};

    QUrlQuery query;
    query.addQueryItem(
        QStringLiteral("filter"),
        QStringLiteral("day = ") + ArtworkEnsure::quoteFilter(dayId));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/occasions/records"));
    url.setQuery(query);
    const ArtworkReply reply = m_transport.get(url, m_token);
    if (reply.status != 200)
        return {};
    return matchOccasion(itemsOf(reply), start, label);
}

void ArtworkChannel::ensurePostcard()
{
    m_lastError.clear();
    m_cachedFileUrl.clear();
    m_dayId.clear();
    m_dayScope.clear();
    m_subjectKey.clear();
    m_subjectId.clear();
    m_dayOccasionKeys.clear();
    m_dayOccasionKeyByLabel.clear();
    m_subjectCollection = QStringLiteral("days");
    m_role = kPostcard;
    m_ensure.endPoll();

    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        m_state = kIdle;
        return;
    }
    if (m_portName.trimmed().isEmpty()) {
        m_state = kIdle;
        return;
    }

    m_state = kChecking;
    m_subjectKey = ArtworkEnsure::daySubjectKey(m_country, m_portName);
    qInfo().noquote() << QStringLiteral("artwork-ensure") << m_subjectKey;
    logStep(QStringLiteral("ensure start"), m_subjectKey);

    if (!authenticate(true))
        return;
    if (!lookupDay())
        return;

    ArtworkEnsure::Job job;
    job.collection = QStringLiteral("days");
    job.subjectId = m_dayId;
    job.subjectKey = m_subjectKey;
    job.role = kPostcard;
    job.scope = m_dayScope;
    job.primary = true;
    m_ensure.ensure(job);
}

void ArtworkChannel::tick()
{
    m_ensure.tick();
}

QString ArtworkChannel::ensureOccasion(const QString &occasionId, const QString &dayId,
                                       const QString &start, const QString &label,
                                       const QString &scope)
{
    const QString resolvedDay = dayId.trimmed().isEmpty() ? m_dayId : dayId;
    QString occId = occasionId.trimmed();
    QString occStart = start;
    QString occLabel = label;

    if (occId.isEmpty()) {
        if (resolvedDay.trimmed().isEmpty())
            return {};
        if (m_baseUrl.isEmpty() || m_password.isEmpty())
            return {};
        if (!authenticate(false)) {
            return {};
        }
        const QJsonObject row = lookupOccasion(QString(), resolvedDay, occStart, occLabel);
        occId = row.value(QStringLiteral("id")).toString();
        if (occId.isEmpty())
            return {};
        const QString liveStart = row.value(QStringLiteral("start")).toString();
        const QString liveLabel = row.value(QStringLiteral("label")).toString();
        if (!liveStart.isEmpty())
            occStart = liveStart;
        if (!liveLabel.isEmpty())
            occLabel = liveLabel;
        if (!row.value(QStringLiteral("scope")).toString().isEmpty() && scope.trimmed().isEmpty())
            m_dayScope = row.value(QStringLiteral("scope")).toString();
    }

    if (!scope.trimmed().isEmpty())
        m_dayScope = scope;

    ArtworkEnsure::Job job;
    job.collection = QStringLiteral("occasions");
    job.subjectId = occId;
    job.subjectKey = occId.trimmed().isEmpty()
        ? ArtworkEnsure::occasionSubjectKey(resolvedDay, occStart, occLabel)
        : ArtworkEnsure::occasionSubjectKey(ArtworkEnsure::getUniqueID(occId));
    job.role = kPostcard;
    job.scope = m_dayScope;
    job.primary = false;

    if (!m_baseUrl.isEmpty() && !m_password.isEmpty())
        authenticate(false);

    const QString key = m_ensure.ensure(job);
    if (!key.isEmpty() && !occLabel.trimmed().isEmpty())
        m_dayOccasionKeyByLabel.insert(ArtworkEnsure::slugPart(occLabel), key);
    return key;
}

void ArtworkChannel::prefetchDayOccasions()
{
    if (m_baseUrl.isEmpty() || m_token.isEmpty() || m_dayId.isEmpty())
        return;

    QUrlQuery query;
    query.addQueryItem(
        QStringLiteral("filter"),
        QStringLiteral("day = ") + ArtworkEnsure::quoteFilter(m_dayId));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/occasions/records"));
    url.setQuery(query);
    const ArtworkReply reply = m_transport.get(url, m_token);
    if (reply.status != 200)
        return;

    const QJsonArray items = itemsOf(reply);
    m_dayOccasionKeys.clear();
    m_dayOccasionKeyByLabel.clear();
    for (const QJsonValue &value : items) {
        const QJsonObject row = value.toObject();
        const QString id = row.value(QStringLiteral("id")).toString();
        if (id.isEmpty())
            continue;
        const QString start = row.value(QStringLiteral("start")).toString();
        const QString label = row.value(QStringLiteral("label")).toString();
        const QString key = ensureOccasion(
            id,
            m_dayId,
            start,
            label,
            row.value(QStringLiteral("scope")).toString());
        if (!key.isEmpty())
            m_dayOccasionKeys.append(key);
    }
}

void ArtworkChannel::retryPending()
{
    if (m_cacheRoot.isEmpty() || m_baseUrl.isEmpty() || m_password.isEmpty())
        return;
    ArtworkCache cache(m_cacheRoot);
    const QJsonArray pending = cache.pendingRequests();
    if (pending.isEmpty())
        return;
    QJsonArray remaining;
    for (const QJsonValue &value : pending) {
        const QJsonObject request = value.toObject();
        const QString key = request.value(QStringLiteral("subject_key")).toString();
        if (key.isEmpty())
            continue;
        if (!cache.pathIfPresent(key, kPostcard).isEmpty())
            continue;
        if (m_token.isEmpty()) {
            remaining.append(request);
            continue;
        }
        ArtworkEnsure::Job job;
        job.collection = request.value(QStringLiteral("subject_collection")).toString();
        job.subjectId = request.value(QStringLiteral("subject_id")).toString();
        job.role = request.value(QStringLiteral("role")).toString();
        job.subjectKey = key;
        job.scope = request.value(QStringLiteral("scope")).toString();
        job.primary = job.collection.isEmpty() || job.collection == QStringLiteral("days");
        m_ensure.ensure(job);
        ArtworkCache after(m_cacheRoot);
        if (cachedFileUrlFor(key).isEmpty() && after.pathIfPresent(key, kPostcard).isEmpty())
            remaining.append(request);
    }
    cache.savePending(remaining);
}

QString ArtworkChannel::artworkState() const
{
    return m_state;
}

bool ArtworkChannel::isPolling() const
{
    return m_ensure.isPolling();
}

QString ArtworkChannel::cachedFileUrl() const
{
    return m_cachedFileUrl;
}

QString ArtworkChannel::cachedFileUrlFor(const QString &subjectKey) const
{
    const QString remembered = m_cachedByKey.value(subjectKey);
    if (!remembered.isEmpty())
        return remembered;
    if (m_cacheRoot.isEmpty() || subjectKey.isEmpty())
        return {};
    ArtworkCache cache(m_cacheRoot);
    return ArtworkCache::fileUrl(cache.pathIfPresent(subjectKey, kPostcard));
}

QString ArtworkChannel::cachedFileUrlForOccasion(const QString &dayId, const QString &start,
                                                 const QString &label) const
{
    const QString exact = ArtworkEnsure::occasionSubjectKey(dayId, start, label);
    const QString hit = cachedFileUrlFor(exact);
    if (!hit.isEmpty())
        return hit;
    const QString byLabel = m_dayOccasionKeyByLabel.value(ArtworkEnsure::slugPart(label));
    if (!byLabel.isEmpty())
        return cachedFileUrlFor(byLabel);
    return {};
}

QString ArtworkChannel::cachedFileUrlForDayOccasion(int index) const
{
    if (index < 0 || index >= m_dayOccasionKeys.size())
        return {};
    return cachedFileUrlFor(m_dayOccasionKeys.at(index));
}

QString ArtworkChannel::getUniqueID(const QString &occasionId)
{
    return ArtworkEnsure::getUniqueID(occasionId);
}

QString ArtworkChannel::occasionSubjectKey(const QString &uniqueId)
{
    return ArtworkEnsure::occasionSubjectKey(uniqueId);
}

QString ArtworkChannel::occasionSubjectKey(const QString &dayId, const QString &start,
                                          const QString &label)
{
    return ArtworkEnsure::occasionSubjectKey(dayId, start, label);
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
