#include "AssetChannel.h"

#include "AssetCache.h"
#include "ArtworkPipelineLog.h"
#include "DayIdentityCache.h"
#include "DayIdentityDescriptor.h"
#include "DayIdentityProject.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QDebug>
#include <QDir>

IAssetTransport::~IAssetTransport() = default;

namespace {

const QString kIdle = QStringLiteral("idle");
const QString kChecking = QStringLiteral("checking");
const QString kRequesting = QStringLiteral("requesting");
const QString kReady = QStringLiteral("ready");
const QString kOffline = QStringLiteral("offline");
const QString kFailed = QStringLiteral("failed");
const QString kPostcard = QStringLiteral("postcard");
const QString kHero = QStringLiteral("hero");
const QString kDays = QStringLiteral("days");
const QString kOccasions = QStringLiteral("occasions");

QString imageNameOf(const QJsonObject &row)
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

bool isInFlightStatus(const QString &status)
{
    return status == QStringLiteral("requested")
        || status == QStringLiteral("generating")
        || status == QStringLiteral("review");
}

bool isTerminalStatus(const QString &status)
{
    return status == QStringLiteral("failed")
        || status == QStringLiteral("rejected")
        || status == QStringLiteral("superseded");
}

QJsonObject matchOccasion(const QJsonArray &items, const QString &start, const QString &label)
{
    if (!label.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            const QString rowLabel = row.value(QStringLiteral("label")).toString();
            if (rowLabel.compare(label, Qt::CaseInsensitive) == 0
                || AssetKeys::slugPart(rowLabel) == AssetKeys::slugPart(label)) {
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

void logStep(const QString &step, const QString &detail = QString())
{
    ArtworkPipelineLog::instance().write(step, detail);
}

QUrlQuery artworkFilter(const SubjectRef &subject)
{
    QUrlQuery query;
    const QString role = subject.role.isEmpty() ? kPostcard : subject.role;
    QString filter;
    if (!subject.id.trimmed().isEmpty()) {
        filter = QStringLiteral("subject_id = ") + AssetKeys::quoteFilter(subject.id)
            + QStringLiteral(" && role = ") + AssetKeys::quoteFilter(role);
    } else {
        filter = QStringLiteral("subject_key = ") + AssetKeys::quoteFilter(subject.key)
            + QStringLiteral(" && role = ") + AssetKeys::quoteFilter(role);
    }
    query.addQueryItem(QStringLiteral("filter"), filter);
    return query;
}

QString artworkKey(const SubjectRef &subject)
{
    if (!subject.key.isEmpty())
        return subject.key;
    if (subject.collection == kOccasions) {
        if (!subject.id.trimmed().isEmpty())
            return AssetKeys::occasionSubjectKey(AssetKeys::getUniqueID(subject.id));
        return AssetKeys::occasionSubjectKey(subject.id, subject.start, subject.label);
    }
    return AssetKeys::daySubjectKey(subject.country, subject.portName);
}

AssetProjection artworkProject(const QJsonArray &items)
{
    AssetProjection out;
    for (const QJsonValue &value : items) {
        const QJsonObject row = value.toObject();
        const QString status = row.value(QStringLiteral("status")).toString();
        const QString image = imageNameOf(row);
        const bool live = (status == QStringLiteral("approved")
                           || status == QStringLiteral("published"))
            && !image.isEmpty();
        const bool inflight = isInFlightStatus(status)
            || ((status == QStringLiteral("approved")
                 || status == QStringLiteral("published"))
                && image.isEmpty());
        if (out.live.isEmpty() && live)
            out.live = row;
        if (out.inFlight.isEmpty() && inflight)
            out.inFlight = row;
        if (out.terminal.isEmpty() && isTerminalStatus(status))
            out.terminal = row;
    }
    if (!out.live.isEmpty()) {
        out.imageName = imageNameOf(out.live);
        out.imageSha = out.live.value(QStringLiteral("image_sha256")).toString();
        out.recordId = out.live.value(QStringLiteral("id")).toString();
        out.adoptedKey = out.live.value(QStringLiteral("subject_key")).toString();
        out.width = out.live.value(QStringLiteral("width")).toInt();
        out.height = out.live.value(QStringLiteral("height")).toInt();
    }
    return out;
}

QUrlQuery captionFilter(const SubjectRef &subject)
{
    QUrlQuery query;
    const QString role = subject.role.isEmpty() ? kHero : subject.role;
    query.addQueryItem(
        QStringLiteral("filter"),
        QStringLiteral("subject_key = ") + AssetKeys::quoteFilter(subject.key)
            + QStringLiteral(" && role = ") + AssetKeys::quoteFilter(role));
    return query;
}

QString captionKey(const SubjectRef &subject)
{
    if (!subject.key.isEmpty())
        return subject.key;
    if (subject.date.isValid())
        return QStringLiteral("days:") + subject.date.toString(QStringLiteral("yyyy-MM-dd"));
    return {};
}

AssetProjection captionProject(const QJsonArray &items)
{
    AssetProjection out;
    QJsonObject published;
    for (const QJsonValue &value : items) {
        const QJsonObject row = value.toObject();
        const QString status = row.value(QStringLiteral("status")).toString();
        const QString text = row.value(QStringLiteral("text")).toString().trimmed();
        if (out.live.isEmpty() && status == QStringLiteral("approved") && !text.isEmpty())
            out.live = row;
        if (published.isEmpty() && status == QStringLiteral("published") && !text.isEmpty())
            published = row;
        if (out.inFlight.isEmpty() && isInFlightStatus(status))
            out.inFlight = row;
        if (out.terminal.isEmpty() && isTerminalStatus(status))
            out.terminal = row;
    }
    if (out.live.isEmpty())
        out.live = published;
    if (!out.live.isEmpty()) {
        out.text = out.live.value(QStringLiteral("text")).toString().trimmed();
        out.recordId = out.live.value(QStringLiteral("id")).toString();
        out.adoptedKey = out.live.value(QStringLiteral("subject_key")).toString();
    }
    return out;
}

} // namespace

AssetDescriptor artworkDescriptor()
{
    AssetDescriptor d;
    d.name = QLatin1String("artwork");
    d.collection = QLatin1String("artworks");
    d.readOnly = false;
    d.filter = &artworkFilter;
    d.subjectKey = &artworkKey;
    d.project = &artworkProject;
    d.refreshMs = 5000;
    d.binaryPayload = true;
    return d;
}

AssetDescriptor captionDescriptor()
{
    AssetDescriptor d;
    d.name = QLatin1String("caption");
    d.collection = QLatin1String("captions");
    d.readOnly = false;
    d.filter = &captionFilter;
    d.subjectKey = &captionKey;
    d.project = &captionProject;
    d.refreshMs = 5000;
    d.binaryPayload = false;
    return d;
}

AssetChannel::AssetChannel(IAssetTransport &transport, QObject *parent)
    : QObject(parent)
    , m_transport(transport)
{
    connect(&m_transport.notifier(), &AssetTransportSignals::finished,
            this, &AssetChannel::onTransportFinished);
}

AssetChannel::~AssetChannel()
{
    qDeleteAll(m_ownedCaches);
}

IAssetTransport &AssetChannel::transport() const
{
    return m_transport;
}

void AssetChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url.trimmed();
}

void AssetChannel::setEmail(const QString &email)
{
    m_email = email.trimmed();
}

void AssetChannel::setPassword(const QString &password)
{
    if (m_password != password)
        m_token.clear();
    m_password = password;
}

void AssetChannel::setPortTitle(const QString &title)
{
    const QString previous = m_portName;
    AssetKeys::parsePortTitle(title, &m_portName, &m_country);
    if (previous != m_portName && !m_primaryKey.isEmpty())
        m_jobs[m_primaryKey].cachedFileUrl.clear();
}

void AssetChannel::setVisibleDate(const QDate &date)
{
    m_visibleDate = date;
}

void AssetChannel::setCacheRoot(const QString &path)
{
    m_cacheRoot = path;
}

void AssetChannel::setCaptionCacheRoot(const QString &path)
{
    m_captionCacheRoot = path;
}

void AssetChannel::setTripId(const QString &id)
{
    m_tripId = id.trimmed();
}

void AssetChannel::setReservation(const QString &reservation)
{
    m_reservation = reservation.trimmed();
}

void AssetChannel::setLiveDateOverride(const QDate &date)
{
    m_liveDateOverride = date;
}

void AssetChannel::bindCache(QLatin1StringView name, AssetCache *cache)
{
    m_boundCaches.insert(QString(name), cache);
}

void AssetChannel::setPollIntervalMs(int ms)
{
    m_pollIntervalMs = ms;
}

int AssetChannel::pollIntervalMs() const
{
    return m_pollIntervalMs;
}

void AssetChannel::setPollTimeoutMs(int ms)
{
    m_pollTimeoutMs = ms;
}

QString AssetChannel::jobKeyFor(const AssetDescriptor &descriptor,
                                const SubjectRef &subject) const
{
    const QString key = descriptor.subjectKey ? descriptor.subjectKey(subject) : subject.key;
    return QString(descriptor.name) + QLatin1Char('|') + key + QLatin1Char('|')
        + (subject.role.isEmpty()
               ? (descriptor.binaryPayload ? kPostcard : kHero)
               : subject.role);
}

AssetCache *AssetChannel::cacheFor(const AssetDescriptor &descriptor)
{
    if (descriptor.cache.store)
        return descriptor.cache.store;
    const QString name = QString(descriptor.name);
    if (AssetCache *bound = m_boundCaches.value(name))
        return bound;
    QString root = m_cacheRoot;
    if (name == QLatin1String("caption") && !m_captionCacheRoot.isEmpty())
        root = m_captionCacheRoot;
    if (root.isEmpty())
        return nullptr;
    AssetCache *&owned = m_ownedCaches[root];
    if (!owned)
        owned = new AssetCache(root);
    return owned;
}

SubjectRef AssetChannel::identitySubject(const AssetDescriptor &descriptor) const
{
    SubjectRef subject;
    subject.collection = kDays;
    subject.role = QStringLiteral("identity");
    subject.primary = true;
    subject.key = QStringLiteral("calendar");
    if (descriptor.subjectKey)
        subject.key = descriptor.subjectKey(subject);
    return subject;
}

void AssetChannel::ensure(const AssetDescriptor &descriptor)
{
    SubjectRef subject;
    if (descriptor.name == QLatin1String("day-identity")) {
        subject = identitySubject(descriptor);
        if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
            m_forceIdentity = false;
        } else if (!m_forceIdentity) {
            const QString key = jobKeyFor(descriptor, subject);
            const Job existing = m_jobs.value(key);
            if (existing.state == kReady && !existing.cachedText.isEmpty()) {
                m_identityKey = key;
                return;
            }
        }
        m_forceIdentity = false;
    } else if (descriptor.name == QLatin1String("caption")) {
        subject.collection = kDays;
        subject.date = m_visibleDate;
        subject.role = kHero;
        subject.primary = true;
        if (descriptor.subjectKey)
            subject.key = descriptor.subjectKey(subject);
    } else {
        subject.collection = kDays;
        subject.country = m_country;
        subject.portName = m_portName;
        subject.date = m_visibleDate;
        subject.role = kPostcard;
        subject.primary = true;
        if (descriptor.subjectKey)
            subject.key = descriptor.subjectKey(subject);
    }
    ensure(descriptor, subject);
}

void AssetChannel::refresh(const AssetDescriptor &descriptor)
{
    if (descriptor.name != QLatin1String("day-identity")) {
        ensure(descriptor);
        return;
    }
    const SubjectRef subject = identitySubject(descriptor);
    const QString key = jobKeyFor(descriptor, subject);
    const auto it = m_jobs.constFind(key);
    if (it != m_jobs.constEnd()) {
        const Phase p = it.value().phase;
        if (p != Phase::Idle && p != Phase::PollWait)
            return;
    }
    m_forceIdentity = true;
    ensure(descriptor);
}

void AssetChannel::ensurePostcard()
{
    ensure(artworkDescriptor());
}

void AssetChannel::ensureHeroCaption()
{
    ensure(captionDescriptor());
}

QString AssetChannel::ensureOccasion(const QString &occasionId, const QString &dayId,
                                     const QString &start, const QString &label,
                                     const QString &scope)
{
    const QString resolvedDay = dayId.trimmed().isEmpty() ? m_dayId : dayId;
    SubjectRef subject;
    subject.collection = kOccasions;
    subject.id = occasionId.trimmed();
    subject.start = start;
    subject.label = label;
    subject.scope = scope.trimmed().isEmpty() ? m_dayScope : scope;
    subject.role = kPostcard;
    subject.primary = false;
    if (subject.id.isEmpty()) {
        if (resolvedDay.trimmed().isEmpty())
            return {};
        if (m_baseUrl.isEmpty() || m_password.isEmpty())
            return {};
        subject.parentId = resolvedDay;
        subject.key = AssetKeys::occasionSubjectKey(resolvedDay, start, label);
    } else {
        subject.key = AssetKeys::occasionSubjectKey(AssetKeys::getUniqueID(subject.id));
    }
    if (!label.trimmed().isEmpty())
        m_dayOccasionKeyByLabel.insert(AssetKeys::slugPart(label), subject.key);

    AssetDescriptor desc = artworkDescriptor();
    ensure(desc, subject);
    return subject.key;
}

void AssetChannel::ensure(const AssetDescriptor &descriptor, const SubjectRef &subject)
{
    SubjectRef filled = subject;
    if (filled.role.isEmpty())
        filled.role = descriptor.binaryPayload ? kPostcard : kHero;
    if (filled.key.isEmpty() && descriptor.subjectKey)
        filled.key = descriptor.subjectKey(filled);

    const bool isCaption = descriptor.name == QLatin1String("caption");
    const bool isIdentity = descriptor.name == QLatin1String("day-identity");
    if (isCaption) {
        if (!filled.date.isValid()) {
            const QString key = jobKeyFor(descriptor, filled);
            Job &idle = m_jobs[key];
            idle.descriptor = descriptor;
            idle.subject = filled;
            idle.state = kIdle;
            m_captionKey = key;
            emitChanged();
            return;
        }
        if (AssetCache *cache = cacheFor(descriptor)) {
            const QString text = cache->textIfPresent(filled.key, filled.role);
            if (!text.isEmpty()) {
                Job preview;
                preview.cachedText = text;
                m_jobs.insert(jobKeyFor(descriptor, filled), preview);
                m_captionKey = jobKeyFor(descriptor, filled);
            }
        }
    } else if (filled.primary && !isIdentity) {
        m_dayOccasionKeys.clear();
        m_dayOccasionKeyByLabel.clear();
    }

    if (m_baseUrl.isEmpty() || m_password.isEmpty()) {
        if (isIdentity) {
            const QString key = jobKeyFor(descriptor, filled);
            Job &idle = m_jobs[key];
            idle.descriptor = descriptor;
            idle.subject = filled;
            idle.state = kIdle;
            idle.subjectKey = filled.key;
            idle.mapKey = key;
            m_identityKey = key;
        } else if (filled.primary && !isCaption) {
            Job idle;
            idle.state = kIdle;
            idle.descriptor = descriptor;
            idle.subject = filled;
            const QString key = jobKeyFor(descriptor, filled);
            m_jobs.insert(key, idle);
            m_primaryKey = key;
        } else if (isCaption) {
            const QString key = jobKeyFor(descriptor, filled);
            Job &job = m_jobs[key];
            job.descriptor = descriptor;
            job.subject = filled;
            job.state = kIdle;
            job.subjectKey = filled.key;
            m_captionKey = key;
        } else if (!filled.primary) {
            persistPending(Job{descriptor, filled, Phase::Idle, {}, {}, {}, {}, filled.key});
        }
        emitChanged();
        return;
    }

    if (!isCaption && !isIdentity && filled.primary && filled.portName.trimmed().isEmpty()) {
        Job idle;
        idle.state = kIdle;
        idle.descriptor = descriptor;
        idle.subject = filled;
        const QString key = jobKeyFor(descriptor, filled);
        m_jobs.insert(key, idle);
        m_primaryKey = key;
        emitChanged();
        return;
    }

    const QString key = jobKeyFor(descriptor, filled);
    Job &job = m_jobs[key];
    const QString keptText = job.cachedText;
    job.descriptor = descriptor;
    job.subject = filled;
    job.subjectKey = filled.key;
    job.mapKey = key;
    if (job.cachedText.isEmpty())
        job.cachedText = keptText;
    job.lastError.clear();
    job.phase = Phase::Idle;
    job.pollElapsedMs = 0;
    if (isIdentity) {
        job.state = kChecking;
        m_identityKey = key;
        logStep(QStringLiteral("day-identity"), QStringLiteral("checking"));
    } else if (filled.primary && !isCaption) {
        job.state = kChecking;
        m_primaryKey = key;
        qInfo().noquote() << QStringLiteral("artwork-ensure") << filled.key;
        logStep(QStringLiteral("ensure start"), filled.key);
    } else if (isCaption) {
        job.state = kChecking;
        m_captionKey = key;
    }
    stopPoll(job);
    startJob(job);
}

void AssetChannel::startJob(Job &job)
{
    if (m_token.isEmpty()) {
        QUrl authUrl(m_baseUrl);
        authUrl.setPath(QStringLiteral("/api/collections/users/auth-with-password"));
        QJsonObject body;
        body.insert(QStringLiteral("identity"),
                    m_email.isEmpty()
                        ? QStringLiteral("artwork-client@tripplanner.local")
                        : m_email);
        body.insert(QStringLiteral("password"), m_password);
        job.phase = Phase::Auth;
        enqueueHttp(job.mapKey, Phase::Auth, true, authUrl,
                    QJsonDocument(body).toJson(QJsonDocument::Compact));
        return;
    }
    if (job.descriptor.name == QLatin1String("day-identity")) {
        beginResolveTrip(job);
        return;
    }
    if (job.subject.id.trimmed().isEmpty()
        && (job.subject.collection == kDays
            || (job.descriptor.name == QLatin1String("caption")))) {
        QUrl daysUrl(m_baseUrl);
        daysUrl.setPath(QStringLiteral("/api/collections/days/records"));
        QUrlQuery daysQuery;
        QString filter;
        if (!job.subject.portName.trimmed().isEmpty()
            || !job.subject.country.trimmed().isEmpty()) {
            filter = QStringLiteral("country = ")
                + AssetKeys::quoteFilter(job.subject.country)
                + QStringLiteral(" && port_name = ")
                + AssetKeys::quoteFilter(job.subject.portName);
            if (job.subject.date.isValid()) {
                filter += QStringLiteral(" && date ~ ")
                    + AssetKeys::quoteFilter(
                        job.subject.date.toString(QStringLiteral("yyyy-MM-dd")));
            }
        } else if (job.subject.date.isValid()) {
            filter = QStringLiteral("date ~ ")
                + AssetKeys::quoteFilter(
                    job.subject.date.toString(QStringLiteral("yyyy-MM-dd")));
        }
        daysQuery.addQueryItem(QStringLiteral("filter"), filter);
        daysQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
        daysUrl.setQuery(daysQuery);
        job.phase = Phase::ResolveDay;
        enqueueHttp(job.mapKey, Phase::ResolveDay, false,
                    daysUrl);
        return;
    }
    if (job.subject.collection == kOccasions && job.subject.id.trimmed().isEmpty()) {
        const QString day = job.subject.parentId.isEmpty() ? m_dayId : job.subject.parentId;
        if (day.isEmpty() || m_baseUrl.isEmpty()) {
            emitChanged();
            return;
        }
        QUrl url(m_baseUrl);
        url.setPath(QStringLiteral("/api/collections/occasions/records"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("filter"),
                           QStringLiteral("day = ") + AssetKeys::quoteFilter(day));
        query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
        url.setQuery(query);
        job.phase = Phase::ResolveOccasion;
        enqueueHttp(job.mapKey, Phase::ResolveOccasion, false,
                    url);
        return;
    }
    beginList(job);
}

void AssetChannel::beginList(Job &job)
{
    if (!job.descriptor.filter)
        return;
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/") + QString(job.descriptor.collection)
                + QStringLiteral("/records"));
    url.setQuery(job.descriptor.filter(job.subject));
    job.phase = Phase::List;
    enqueueHttp(job.mapKey, Phase::List, false, url);
}

void AssetChannel::beginCreate(Job &job)
{
    if (job.descriptor.readOnly)
        return;
    if (job.subject.primary || job.descriptor.name == QLatin1String("caption"))
        job.state = kRequesting;
    QJsonObject body;
    body.insert(QStringLiteral("scope"),
                job.subject.scope.isEmpty() ? m_dayScope : job.subject.scope);
    body.insert(QStringLiteral("created_by"), m_userId);
    body.insert(QStringLiteral("subject_collection"),
                job.subject.collection.isEmpty() ? kDays : job.subject.collection);
    body.insert(QStringLiteral("subject_id"), job.subject.id);
    body.insert(QStringLiteral("role"), job.subject.role);
    body.insert(QStringLiteral("status"), QStringLiteral("requested"));
    QUrl createUrl(m_baseUrl);
    createUrl.setPath(QStringLiteral("/api/collections/")
                      + QString(job.descriptor.collection)
                      + QStringLiteral("/records"));
    job.phase = Phase::Create;
    enqueueHttp(job.mapKey, Phase::Create, true, createUrl,
                QJsonDocument(body).toJson(QJsonDocument::Compact));
    if (job.descriptor.binaryPayload)
        logStep(QStringLiteral("POST requested"),
                job.subjectKey + QLatin1Char(' ') + QStringLiteral("pending"));
}

void AssetChannel::beginDownload(Job &job)
{
    const QString file = imageNameOf(job.liveRow);
    const QString id = job.liveRow.value(QStringLiteral("id")).toString();
    QUrl fileUrlReq(m_baseUrl);
    fileUrlReq.setPath(QStringLiteral("/api/files/artworks/") + id + QLatin1Char('/')
                       + file);
    QUrl tokenUrl(m_baseUrl);
    tokenUrl.setPath(QStringLiteral("/api/files/token"));
    job.phase = Phase::FileToken;
    enqueueHttp(job.mapKey, Phase::FileToken, true, tokenUrl,
                QByteArrayLiteral("{}"));
    job.liveRow.insert(QStringLiteral("_fileUrl"), fileUrlReq.toString());
}

void AssetChannel::enqueueHttp(const QString &jobKey, Phase phase, bool isPost,
                               const QUrl &url, const QByteArray &json)
{
    PendingHttp req;
    req.jobKey = jobKey;
    req.phase = phase;
    req.isPost = isPost;
    req.url = url;
    req.bearer = m_token;
    req.json = json;
    m_queue.append(req);
    pump();
}

void AssetChannel::pump()
{
    if (m_awaitingReply || m_queue.isEmpty())
        return;
    const PendingHttp req = m_queue.takeFirst();
    m_awaitingReply = true;
    m_currentJobKey = req.jobKey;
    m_currentPhase = req.phase;
    if (req.isPost)
        m_transport.postAsync(req.url, req.bearer, req.json);
    else
        m_transport.getAsync(req.url, req.bearer);
}

void AssetChannel::onTransportFinished(const ArtworkReply &reply)
{
    const QString key = m_currentJobKey;
    const Phase phase = m_currentPhase;
    m_awaitingReply = false;
    m_currentJobKey.clear();
    m_currentPhase = Phase::Idle;

    auto it = m_jobs.find(key);
    if (it == m_jobs.end()) {
        pump();
        return;
    }
    Job &job = it.value();
    switch (phase) {
    case Phase::Auth:
        handleAuth(job, reply);
        break;
    case Phase::ResolveTrip:
        handleResolveTrip(job, reply);
        break;
    case Phase::ListDays:
        handleListDays(job, reply);
        break;
    case Phase::ResolveDay:
        handleResolveDay(job, reply);
        break;
    case Phase::ResolveOccasion:
        handleResolveOccasion(job, reply);
        break;
    case Phase::List:
        handleList(job, reply, false);
        break;
    case Phase::PollList:
        handleList(job, reply, true);
        break;
    case Phase::FileToken:
        handleFileToken(job, reply);
        break;
    case Phase::Download:
        handleDownload(job, reply);
        break;
    case Phase::Create:
        handleCreate(job, reply);
        break;
    case Phase::Relist:
        handleRelist(job, reply);
        break;
    default:
        break;
    }
    pump();
}

void AssetChannel::beginResolveTrip(Job &job)
{
    job.identityTrip = {};
    job.identityDays = QJsonArray();
    job.identityPage = 1;
    job.identityTotalPages = 1;
    QUrl url(m_baseUrl);
    if (!m_tripId.isEmpty()) {
        url.setPath(QStringLiteral("/api/collections/trips/records/") + m_tripId);
    } else {
        url.setPath(QStringLiteral("/api/collections/trips/records"));
        url.setQuery(dayIdentityTripListQuery());
    }
    job.phase = Phase::ResolveTrip;
    enqueueHttp(job.mapKey, Phase::ResolveTrip, false, url);
}

void AssetChannel::handleResolveTrip(Job &job, const ArtworkReply &reply)
{
    if (reply.status == 0) {
        failJob(job, kOffline, reply.error);
        return;
    }
    const bool byId = !m_tripId.isEmpty();
    if (byId) {
        if (reply.status != 200) {
            failJob(job, kFailed, QStringLiteral("trip lookup failed"));
            return;
        }
        const QJsonObject trip = dayIdentityTripFromReply(objectOf(reply));
        if (!dayIdentityTripOk(trip)) {
            failJob(job, kFailed, QStringLiteral("trip lookup failed"));
            return;
        }
        job.identityTrip = trip;
        beginListDays(job);
        return;
    }
    if (reply.status != 200) {
        failJob(job, kFailed, QStringLiteral("no trip"));
        return;
    }
    const QJsonObject trip = pickDayIdentityTrip(itemsOf(reply), m_reservation);
    if (!dayIdentityTripOk(trip)) {
        failJob(job, kFailed, QStringLiteral("no trip"));
        return;
    }
    job.identityTrip = trip;
    beginListDays(job);
}

void AssetChannel::beginListDays(Job &job)
{
    const QString tripId = job.identityTrip.value(QStringLiteral("id")).toString();
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/days/records"));
    url.setQuery(dayIdentityDaysQuery(tripId, job.identityPage));
    job.phase = Phase::ListDays;
    enqueueHttp(job.mapKey, Phase::ListDays, false, url);
}

void AssetChannel::handleListDays(Job &job, const ArtworkReply &reply)
{
    if (reply.status == 0) {
        failJob(job, kOffline, reply.error);
        return;
    }
    if (reply.status != 200) {
        failJob(job, kFailed, QStringLiteral("day list failed"));
        return;
    }
    const QJsonObject body = objectOf(reply);
    const QJsonArray items = itemsOf(reply);
    if (job.identityPage <= 1 && items.isEmpty()) {
        failJob(job, kFailed, QStringLiteral("empty days"));
        return;
    }
    for (const QJsonValue &value : items)
        job.identityDays.append(value);
    job.identityTotalPages = dayIdentityTotalPages(body);
    if (job.identityPage < job.identityTotalPages) {
        ++job.identityPage;
        beginListDays(job);
        return;
    }
    applyIdentity(job);
}

void AssetChannel::applyIdentity(Job &job)
{
    QDate live = m_liveDateOverride;
    DayIdentitySnapshot snap = projectSnapshot(job.identityTrip, job.identityDays, live);
    if (!snap.liveDate.isValid() && !snap.days.isEmpty())
        snap.liveDate = snap.days.first().date;
    if (snap.days.isEmpty()) {
        failJob(job, kFailed, QStringLiteral("empty days"));
        return;
    }
    const QJsonObject json = DayIdentityCache::toServerJson(snap);
    job.cachedText = QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact));
    if (AssetCache *cache = cacheFor(job.descriptor))
        cache->writeText(job.subjectKey, job.subject.role, job.cachedText);
    stopPoll(job);
    job.state = kReady;
    job.lastError.clear();
    job.phase = Phase::Idle;
    const DayIdentityRow *halifax = nullptr;
    for (const DayIdentityRow &row : snap.days) {
        if (row.date == snap.liveDate) {
            halifax = &row;
            break;
        }
    }
    const DayIdentityRow &shown = halifax ? *halifax : snap.days.first();
    logStep(QStringLiteral("day-identity"),
            job.state + QLatin1Char(' ') + shown.date.toString(Qt::ISODate)
                + QLatin1Char(' ') + shown.portTitle + QLatin1Char(' ')
                + QString::number(shown.dayNumber) + QLatin1Char('/')
                + QString::number(snap.trip.dayCount));
    emitChanged();
}

void AssetChannel::handleAuth(Job &job, const ArtworkReply &reply)
{
    if (reply.status == 0) {
        if (job.subject.primary || job.descriptor.name == QLatin1String("caption"))
            failJob(job, kOffline, reply.error);
        else
            persistPending(job);
        return;
    }
    if (reply.status != 200) {
        m_token.clear();
        m_userId.clear();
        if (job.subject.primary || job.descriptor.name == QLatin1String("caption"))
            failJob(job, kFailed, QStringLiteral("login failed"));
        else
            persistPending(job);
        return;
    }
    const QJsonObject rec = objectOf(reply);
    m_token = rec.value(QStringLiteral("token")).toString();
    m_userId = rec.value(QStringLiteral("record")).toObject()
                   .value(QStringLiteral("id")).toString();
    if (m_token.isEmpty()) {
        if (job.subject.primary || job.descriptor.name == QLatin1String("caption"))
            failJob(job, kFailed, QStringLiteral("login failed"));
        else
            persistPending(job);
        return;
    }
    startJob(job);
}

void AssetChannel::handleResolveDay(Job &job, const ArtworkReply &reply)
{
    if (reply.status == 0) {
        failJob(job, kOffline, reply.error);
        return;
    }
    if (reply.status != 200) {
        failJob(job, kFailed, QStringLiteral("day lookup failed"));
        return;
    }
    const QJsonArray dayItems = itemsOf(reply);
    if (dayItems.isEmpty()) {
        failJob(job, kFailed, QStringLiteral("no day"));
        return;
    }
    const QJsonObject day = dayItems.at(0).toObject();
    m_dayId = day.value(QStringLiteral("id")).toString();
    m_dayScope = day.value(QStringLiteral("scope")).toString();
    job.subject.id = m_dayId;
    if (job.subject.scope.isEmpty())
        job.subject.scope = m_dayScope;
    beginList(job);
    if (job.subject.primary && job.descriptor.binaryPayload)
        prefetchDayOccasions();
}

void AssetChannel::handleResolveOccasion(Job &job, const ArtworkReply &reply)
{
    if (job.subject.key.startsWith(QLatin1String("prefetch:"))) {
        if (reply.status != 200) {
            job.phase = Phase::Idle;
            emitChanged();
            return;
        }
        m_dayOccasionKeys.clear();
        m_dayOccasionKeyByLabel.clear();
        for (const QJsonValue &value : itemsOf(reply)) {
            const QJsonObject row = value.toObject();
            const QString id = row.value(QStringLiteral("id")).toString();
            if (id.isEmpty())
                continue;
            const QString key = ensureOccasion(
                id, m_dayId, row.value(QStringLiteral("start")).toString(),
                row.value(QStringLiteral("label")).toString(),
                row.value(QStringLiteral("scope")).toString());
            if (!key.isEmpty() && !m_dayOccasionKeys.contains(key))
                m_dayOccasionKeys.append(key);
        }
        job.phase = Phase::Idle;
        emitChanged();
        return;
    }
    if (reply.status != 200) {
        emitChanged();
        return;
    }
    const QJsonObject row = matchOccasion(itemsOf(reply), job.subject.start, job.subject.label);
    const QString occId = row.value(QStringLiteral("id")).toString();
    if (occId.isEmpty()) {
        emitChanged();
        return;
    }
    job.subject.id = occId;
    const QString liveStart = row.value(QStringLiteral("start")).toString();
    const QString liveLabel = row.value(QStringLiteral("label")).toString();
    if (!liveStart.isEmpty())
        job.subject.start = liveStart;
    if (!liveLabel.isEmpty())
        job.subject.label = liveLabel;
    if (!row.value(QStringLiteral("scope")).toString().isEmpty()
        && job.subject.scope.trimmed().isEmpty()) {
        m_dayScope = row.value(QStringLiteral("scope")).toString();
        job.subject.scope = m_dayScope;
    }
    job.subject.key = AssetKeys::occasionSubjectKey(AssetKeys::getUniqueID(occId));
    job.subjectKey = job.subject.key;
    if (!job.subject.label.trimmed().isEmpty())
        m_dayOccasionKeyByLabel.insert(AssetKeys::slugPart(job.subject.label), job.subject.key);
    beginList(job);
}

void AssetChannel::handleList(Job &job, const ArtworkReply &reply, bool fromPoll)
{
    if (job.descriptor.binaryPayload)
        logStep(fromPoll ? QStringLiteral("poll tick") : QStringLiteral("list GET"),
                job.subjectKey);
    if (reply.status == 0) {
        persistPending(job);
        failJob(job, kOffline, reply.error);
        if (job.descriptor.binaryPayload)
            logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        return;
    }
    const QString lookupFail = job.descriptor.binaryPayload
        ? QStringLiteral("artwork lookup failed")
        : QStringLiteral("caption lookup failed");
    if (reply.status != 200) {
        if (!fromPoll)
            persistPending(job);
        failJob(job, kFailed, lookupFail);
        if (job.descriptor.binaryPayload)
            logStep(QStringLiteral("fail"), lookupFail);
        return;
    }

    const QJsonArray items = itemsOf(reply);
    AssetProjection proj = job.descriptor.project
        ? job.descriptor.project(items)
        : AssetProjection{};
    if (job.descriptor.binaryPayload) {
        logStep(QStringLiteral("list GET"),
                QStringLiteral("status=%1 items=%2 live=%3 inflight=%4")
                    .arg(reply.status)
                    .arg(items.size())
                    .arg(proj.live.isEmpty() ? 0 : 1)
                    .arg(proj.inFlight.isEmpty() ? 0 : 1));
    }
    if (!proj.live.isEmpty()) {
        if (job.descriptor.binaryPayload)
            logStep(QStringLiteral("skip-live"), job.subjectKey);
        applyLive(job, proj);
        return;
    }
    if (fromPoll && proj.inFlight.isEmpty() && !proj.terminal.isEmpty()) {
        failJob(job, kFailed,
                job.descriptor.binaryPayload ? QStringLiteral("artwork failed")
                                             : QStringLiteral("caption failed"));
        if (job.descriptor.binaryPayload)
            logStep(QStringLiteral("fail"), QStringLiteral("artwork failed"));
        return;
    }
    if (fromPoll) {
        const int interval = job.descriptor.refreshMs > 0
            ? job.descriptor.refreshMs
            : m_pollIntervalMs;
        job.pollElapsedMs += interval;
        if (job.pollElapsedMs >= m_pollTimeoutMs) {
            failJob(job, kFailed, QStringLiteral("poll timeout"));
            if (job.descriptor.binaryPayload)
                logStep(QStringLiteral("fail"), QStringLiteral("poll timeout"));
            return;
        }
        beginPoll(job);
        return;
    }
    if (!proj.inFlight.isEmpty()) {
        beginPoll(job);
        return;
    }
    beginCreate(job);
}

void AssetChannel::applyLive(Job &job, const AssetProjection &proj)
{
    const QString previousKey = job.subjectKey;
    if (!proj.adoptedKey.trimmed().isEmpty()) {
        job.subjectKey = proj.adoptedKey;
        job.subject.key = proj.adoptedKey;
        if (!previousKey.isEmpty() && previousKey != job.subjectKey) {
            const int idx = m_dayOccasionKeys.indexOf(previousKey);
            if (idx >= 0)
                m_dayOccasionKeys.replace(idx, job.subjectKey);
        }
    }
    stopPoll(job);
    dropPending(job);
    if (!job.descriptor.binaryPayload) {
        if (proj.text.isEmpty())
            return;
        job.cachedText = proj.text;
        if (AssetCache *cache = cacheFor(job.descriptor))
            cache->writeText(job.subjectKey, job.subject.role, proj.text);
        job.state = kReady;
        job.phase = Phase::Idle;
        emitChanged();
        return;
    }

    job.liveRow = proj.live;
    if (AssetCache *cache = cacheFor(job.descriptor)) {
        const QString fresh = cache->pathIfFresh(job.subjectKey, job.subject.role, proj.imageSha);
        if (!fresh.isEmpty()) {
            const QString fileUrl = AssetCache::fileUrl(fresh);
            m_cachedByKey.insert(job.subjectKey, fileUrl);
            if (!previousKey.isEmpty())
                m_cachedByKey.insert(previousKey, fileUrl);
            job.cachedFileUrl = fileUrl;
            if (job.subject.primary) {
                job.state = kReady;
                logStep(QStringLiteral("cache write"), QDir::toNativeSeparators(fresh));
                logStep(QStringLiteral("ready"), job.subjectKey + QLatin1Char(' ') + fileUrl);
                qInfo().noquote() << QStringLiteral("artwork-ready") << job.subjectKey
                                  << fileUrl;
            }
            job.phase = Phase::Idle;
            emitChanged();
            return;
        }
    }
    beginDownload(job);
}

void AssetChannel::handleFileToken(Job &job, const ArtworkReply &reply)
{
    QUrl fileUrlReq(job.liveRow.value(QStringLiteral("_fileUrl")).toString());
    if (reply.status == 200
        && !objectOf(reply).value(QStringLiteral("token")).toString().isEmpty()) {
        const QString fileToken = objectOf(reply).value(QStringLiteral("token")).toString();
        QUrlQuery query(fileUrlReq.query());
        query.addQueryItem(QStringLiteral("token"), fileToken);
        fileUrlReq.setQuery(query);
        logStep(QStringLiteral("token"), QStringLiteral("ok"));
    } else {
        logStep(QStringLiteral("token"), QStringLiteral("fail"));
    }
    job.phase = Phase::Download;
    enqueueHttp(job.mapKey, Phase::Download, false, fileUrlReq);
}

void AssetChannel::handleDownload(Job &job, const ArtworkReply &reply)
{
    logStep(QStringLiteral("download"),
            QStringLiteral("status=%1 bytes=%2").arg(reply.status).arg(reply.body.size()));
    if (reply.status == 0) {
        persistPending(job);
        if (job.subject.primary)
            failJob(job, kOffline, reply.error);
        else
            emitChanged();
        logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        return;
    }
    if (reply.status != 200 || reply.body.isEmpty()) {
        if (job.subject.primary)
            failJob(job, kFailed, QStringLiteral("download failed"));
        else
            emitChanged();
        logStep(QStringLiteral("fail"), QStringLiteral("download failed"));
        return;
    }
    QString fileUrl;
    if (AssetCache *cache = cacheFor(job.descriptor)) {
        const QString path = cache->write(
            job.subjectKey, job.subject.role, reply.body,
            job.liveRow.value(QStringLiteral("image_sha256")).toString(),
            job.liveRow.value(QStringLiteral("id")).toString(),
            job.liveRow.value(QStringLiteral("width")).toInt(),
            job.liveRow.value(QStringLiteral("height")).toInt());
        fileUrl = AssetCache::fileUrl(path);
        if (!path.isEmpty())
            logStep(QStringLiteral("cache write"), QDir::toNativeSeparators(path));
    }
    m_cachedByKey.insert(job.subjectKey, fileUrl);
    if (!job.subject.key.isEmpty())
        m_cachedByKey.insert(job.subject.key, fileUrl);
    job.cachedFileUrl = fileUrl;
    if (job.subject.primary)
        job.state = kReady;
    job.phase = Phase::Idle;
    logStep(QStringLiteral("ready"), job.subjectKey + QLatin1Char(' ') + fileUrl);
    qInfo().noquote() << QStringLiteral("artwork-ready") << job.subjectKey << fileUrl;
    emitChanged();
}

void AssetChannel::beginRelist(Job &job)
{
    if (!job.descriptor.filter)
        return;
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/") + QString(job.descriptor.collection)
                + QStringLiteral("/records"));
    url.setQuery(job.descriptor.filter(job.subject));
    job.phase = Phase::Relist;
    enqueueHttp(job.mapKey, Phase::Relist, false, url);
}

void AssetChannel::handleRelist(Job &job, const ArtworkReply &reply)
{
    if (reply.status == 0) {
        persistPending(job);
        failJob(job, kOffline, reply.error);
        return;
    }
    const QString lookupFail = job.descriptor.binaryPayload
        ? QStringLiteral("artwork lookup failed")
        : QStringLiteral("caption lookup failed");
    if (reply.status != 200) {
        failJob(job, kFailed, lookupFail);
        return;
    }
    const AssetProjection proj = job.descriptor.project
        ? job.descriptor.project(itemsOf(reply))
        : AssetProjection{};
    if (!proj.live.isEmpty()) {
        applyLive(job, proj);
        return;
    }
    if (!proj.inFlight.isEmpty()) {
        beginPoll(job);
        return;
    }
    failJob(job, kFailed, QStringLiteral("create conflict"));
}

void AssetChannel::handleCreate(Job &job, const ArtworkReply &reply)
{
    if (job.descriptor.binaryPayload)
        logStep(QStringLiteral("POST requested"),
                job.subjectKey + QLatin1Char(' ') + QString::number(reply.status));
    if (reply.status == 0) {
        persistPending(job);
        failJob(job, kOffline, reply.error);
        return;
    }
    if (uniqueConflict(reply)) {
        beginRelist(job);
        return;
    }
    if (reply.status != 200 && reply.status != 201) {
        persistPending(job);
        failJob(job, kFailed, QStringLiteral("create failed"));
        return;
    }
    const QString adopted = objectOf(reply).value(QStringLiteral("subject_key")).toString();
    if (!adopted.isEmpty()) {
        job.subjectKey = adopted;
        job.subject.key = adopted;
    }
    beginPoll(job);
}

void AssetChannel::beginPoll(Job &job)
{
    if (job.subject.primary || job.descriptor.name == QLatin1String("caption"))
        job.state = kRequesting;
    job.phase = Phase::PollWait;
    if (!job.timer) {
        job.timer = new QTimer(this);
        job.timer->setSingleShot(true);
        const QString key = job.mapKey;
        connect(job.timer, &QTimer::timeout, this, [this, key]() { onPollTimeout(key); });
    }
    int interval = m_pollIntervalMs;
    if (job.descriptor.refreshMs > 0 && m_pollIntervalMs == 5000)
        interval = job.descriptor.refreshMs;
    if (m_pollIntervalMs != 5000)
        interval = m_pollIntervalMs;
    job.timer->start(qMax(1, interval));
    emitChanged();
}

void AssetChannel::stopPoll(Job &job)
{
    if (job.timer)
        job.timer->stop();
    if (job.phase == Phase::PollWait || job.phase == Phase::PollList)
        job.phase = Phase::Idle;
    job.pollElapsedMs = 0;
}

void AssetChannel::onPollTimeout(const QString &key)
{
    auto it = m_jobs.find(key);
    if (it == m_jobs.end())
        return;
    Job &job = it.value();
    if (job.phase != Phase::PollWait)
        return;
    if (!job.descriptor.filter)
        return;
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/") + QString(job.descriptor.collection)
                + QStringLiteral("/records"));
    url.setQuery(job.descriptor.filter(job.subject));
    job.phase = Phase::PollList;
    enqueueHttp(key, Phase::PollList, false, url);
}

void AssetChannel::failJob(Job &job, const QString &state, const QString &error)
{
    stopPoll(job);
    if (job.subject.primary || job.descriptor.name == QLatin1String("caption")
        || job.descriptor.name == QLatin1String("day-identity")) {
        job.state = state;
        job.lastError = error;
    }
    job.phase = Phase::Idle;
    emitChanged();
}

void AssetChannel::persistPending(const Job &job)
{
    if (!job.descriptor.binaryPayload)
        return;
    AssetCache *cache = cacheFor(job.descriptor);
    if (!cache)
        return;
    if (job.subjectKey.isEmpty() || job.subject.id.isEmpty())
        return;
    QJsonObject request;
    request.insert(QStringLiteral("subject_collection"),
                   job.subject.collection.isEmpty() ? kDays : job.subject.collection);
    request.insert(QStringLiteral("subject_id"), job.subject.id);
    request.insert(QStringLiteral("role"), job.subject.role);
    request.insert(QStringLiteral("scope"),
                   job.subject.scope.isEmpty() ? m_dayScope : job.subject.scope);
    request.insert(QStringLiteral("subject_key"), job.subjectKey);
    cache->enqueuePending(request);
}

void AssetChannel::dropPending(const Job &job)
{
    if (!job.descriptor.binaryPayload)
        return;
    AssetCache *cache = cacheFor(job.descriptor);
    if (!cache)
        return;
    QJsonArray remaining;
    for (const QJsonValue &value : cache->pendingRequests()) {
        if (value.toObject().value(QStringLiteral("subject_key")).toString() != job.subjectKey)
            remaining.append(value);
    }
    cache->savePending(remaining);
}

void AssetChannel::prefetchDayOccasions()
{
    if (m_baseUrl.isEmpty() || m_token.isEmpty() || m_dayId.isEmpty())
        return;
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/occasions/records"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("day = ") + AssetKeys::quoteFilter(m_dayId));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    url.setQuery(query);
    SubjectRef subject;
    subject.collection = kOccasions;
    subject.role = kPostcard;
    subject.primary = false;
    subject.key = QStringLiteral("prefetch:") + m_dayId;
    AssetDescriptor desc = artworkDescriptor();
    const QString key = jobKeyFor(desc, subject);
    Job &job = m_jobs[key];
    job.descriptor = desc;
    job.subject = subject;
    job.mapKey = key;
    job.phase = Phase::ResolveOccasion;
    enqueueHttp(key, Phase::ResolveOccasion, false, url);
}

void AssetChannel::retryPending()
{
    AssetDescriptor desc = artworkDescriptor();
    AssetCache *cache = cacheFor(desc);
    if (!cache || m_baseUrl.isEmpty() || m_password.isEmpty())
        return;
    const QJsonArray pending = cache->pendingRequests();
    if (pending.isEmpty())
        return;
    QJsonArray remaining;
    for (const QJsonValue &value : pending) {
        const QJsonObject request = value.toObject();
        const QString key = request.value(QStringLiteral("subject_key")).toString();
        if (key.isEmpty())
            continue;
        if (!cache->pathIfPresent(key, kPostcard).isEmpty())
            continue;
        if (m_token.isEmpty()) {
            remaining.append(request);
            continue;
        }
        SubjectRef subject;
        subject.collection = request.value(QStringLiteral("subject_collection")).toString();
        subject.id = request.value(QStringLiteral("subject_id")).toString();
        subject.role = request.value(QStringLiteral("role")).toString();
        if (subject.role.isEmpty())
            subject.role = kPostcard;
        subject.key = key;
        subject.scope = request.value(QStringLiteral("scope")).toString();
        subject.primary = subject.collection.isEmpty() || subject.collection == kDays;
        remaining.append(request);
        ensure(desc, subject);
    }
    cache->savePending(remaining);
}

QString AssetChannel::artworkState() const
{
    if (m_primaryKey.isEmpty())
        return {};
    return m_jobs.value(m_primaryKey).state;
}

QString AssetChannel::captionState() const
{
    if (m_captionKey.isEmpty())
        return {};
    return m_jobs.value(m_captionKey).state;
}

QString AssetChannel::identityState() const
{
    if (m_identityKey.isEmpty())
        return {};
    return m_jobs.value(m_identityKey).state;
}

QString AssetChannel::identityText() const
{
    if (m_identityKey.isEmpty())
        return {};
    return m_jobs.value(m_identityKey).cachedText;
}

QString AssetChannel::identityError() const
{
    if (m_identityKey.isEmpty())
        return {};
    return m_jobs.value(m_identityKey).lastError;
}

bool AssetChannel::isPolling() const
{
    for (auto it = m_jobs.constBegin(); it != m_jobs.constEnd(); ++it) {
        if (it.value().phase == Phase::PollWait || it.value().phase == Phase::PollList)
            return true;
    }
    return false;
}

bool AssetChannel::hasInFlightRequest() const
{
    if (m_awaitingReply || !m_queue.isEmpty())
        return true;
    for (auto it = m_jobs.constBegin(); it != m_jobs.constEnd(); ++it) {
        const Phase p = it.value().phase;
        if (p != Phase::Idle && p != Phase::PollWait)
            return true;
    }
    return false;
}

QString AssetChannel::cachedFileUrl() const
{
    if (m_primaryKey.isEmpty())
        return {};
    return m_jobs.value(m_primaryKey).cachedFileUrl;
}

QString AssetChannel::cachedFileUrlFor(const QString &subjectKey) const
{
    const QString remembered = m_cachedByKey.value(subjectKey);
    if (!remembered.isEmpty())
        return remembered;
    if (m_cacheRoot.isEmpty() || subjectKey.isEmpty())
        return {};
    AssetCache cache(m_cacheRoot);
    return AssetCache::fileUrl(cache.pathIfPresent(subjectKey, kPostcard));
}

QString AssetChannel::cachedFileUrlForOccasion(const QString &dayId, const QString &start,
                                               const QString &label) const
{
    const QString exact = AssetKeys::occasionSubjectKey(dayId, start, label);
    const QString hit = cachedFileUrlFor(exact);
    if (!hit.isEmpty())
        return hit;
    const QString byLabel = m_dayOccasionKeyByLabel.value(AssetKeys::slugPart(label));
    if (!byLabel.isEmpty())
        return cachedFileUrlFor(byLabel);
    return {};
}

QString AssetChannel::cachedFileUrlForDayOccasion(int index) const
{
    if (index < 0 || index >= m_dayOccasionKeys.size())
        return {};
    return cachedFileUrlFor(m_dayOccasionKeys.at(index));
}

QString AssetChannel::cachedText() const
{
    if (m_captionKey.isEmpty())
        return {};
    return m_jobs.value(m_captionKey).cachedText;
}

QString AssetChannel::lastError() const
{
    if (!m_identityKey.isEmpty() && !m_jobs.value(m_identityKey).lastError.isEmpty())
        return m_jobs.value(m_identityKey).lastError;
    if (!m_primaryKey.isEmpty() && !m_jobs.value(m_primaryKey).lastError.isEmpty())
        return m_jobs.value(m_primaryKey).lastError;
    if (!m_captionKey.isEmpty())
        return m_jobs.value(m_captionKey).lastError;
    return {};
}

QString AssetChannel::password() const
{
    return m_password;
}

QString AssetChannel::token() const
{
    return m_token;
}

QString AssetChannel::country() const
{
    return m_country;
}

QString AssetChannel::portName() const
{
    return m_portName;
}

QString AssetChannel::dayId() const
{
    return m_dayId;
}

QString AssetChannel::dayScope() const
{
    return m_dayScope;
}

QString AssetChannel::subjectKey() const
{
    if (!m_primaryKey.isEmpty() && !m_jobs.value(m_primaryKey).subjectKey.isEmpty())
        return m_jobs.value(m_primaryKey).subjectKey;
    if (!m_captionKey.isEmpty() && !m_jobs.value(m_captionKey).subjectKey.isEmpty())
        return m_jobs.value(m_captionKey).subjectKey;
    for (auto it = m_jobs.constBegin(); it != m_jobs.constEnd(); ++it) {
        if (!it.value().subjectKey.isEmpty()
            && !it.value().subjectKey.startsWith(QLatin1String("prefetch:")))
            return it.value().subjectKey;
    }
    return {};
}

QString AssetChannel::getUniqueID(const QString &occasionId)
{
    return AssetKeys::getUniqueID(occasionId);
}

QString AssetChannel::occasionSubjectKey(const QString &uniqueId)
{
    return AssetKeys::occasionSubjectKey(uniqueId);
}

QString AssetChannel::occasionSubjectKey(const QString &dayId, const QString &start,
                                         const QString &label)
{
    return AssetKeys::occasionSubjectKey(dayId, start, label);
}

void AssetChannel::emitChanged()
{
    emit jobChanged();
}

QJsonObject AssetChannel::objectOf(const ArtworkReply &reply) const
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

QJsonArray AssetChannel::itemsOf(const ArtworkReply &reply) const
{
    return objectOf(reply).value(QStringLiteral("items")).toArray();
}

bool AssetChannel::uniqueConflict(const ArtworkReply &reply)
{
    if (reply.status != 400)
        return false;
    return reply.body.contains("validation_not_unique");
}
