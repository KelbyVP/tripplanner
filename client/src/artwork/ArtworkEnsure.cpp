#include "ArtworkEnsure.h"

#include "ArtworkCache.h"
#include "ArtworkPipelineLog.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QDebug>
#include <QUrl>
#include <QUrlQuery>

namespace {

const QString kRequesting = QStringLiteral("requesting");
const QString kReady = QStringLiteral("ready");
const QString kOffline = QStringLiteral("offline");
const QString kFailed = QStringLiteral("failed");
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

void setPrimaryState(ArtworkEnsure::Host &host, const QString &state)
{
    if (host.state)
        *host.state = state;
}

void setPrimaryError(ArtworkEnsure::Host &host, const QString &error)
{
    if (host.lastError)
        *host.lastError = error;
}

} // namespace

QString ArtworkEnsure::slugPart(const QString &value)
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

QString ArtworkEnsure::quoteFilter(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QString ArtworkEnsure::daySubjectKey(const QString &country, const QString &placeName)
{
    return QStringLiteral("days:") + slugPart(country) + QLatin1Char('/')
        + slugPart(placeName);
}

QString ArtworkEnsure::getUniqueID(const QString &occasionId)
{
    return slugPart(occasionId);
}

QString ArtworkEnsure::occasionSubjectKey(const QString &uniqueId)
{
    return QStringLiteral("occasions:") + getUniqueID(uniqueId);
}

QString ArtworkEnsure::occasionSubjectKey(const QString &dayId, const QString &start,
                                          const QString &label)
{
    return QStringLiteral("occasions:") + slugPart(dayId) + QLatin1Char('/')
        + slugPart(start) + QLatin1Char('/') + slugPart(label);
}

QString ArtworkEnsure::startFromTime(const QString &time)
{
    const QString trimmed = time.trimmed();
    if (trimmed.isEmpty())
        return {};
    QString clock;
    QString mer;
    const int sp = trimmed.indexOf(QLatin1Char(' '));
    if (sp < 0) {
        clock = trimmed;
    } else {
        clock = trimmed.left(sp);
        mer = trimmed.mid(sp + 1).trimmed().toUpper();
    }
    const QStringList parts = clock.split(QLatin1Char(':'));
    if (parts.size() < 2)
        return {};
    bool okH = false;
    bool okM = false;
    int h = parts.at(0).toInt(&okH);
    int m = parts.at(1).toInt(&okM);
    if (!okH || !okM)
        return {};
    if (mer == QLatin1String("PM") && h < 12)
        h += 12;
    if (mer == QLatin1String("AM") && h == 12)
        h = 0;
    return QStringLiteral("%1:%2")
        .arg(h, 2, 10, QLatin1Char('0'))
        .arg(m, 2, 10, QLatin1Char('0'));
}

ArtworkEnsure::ArtworkEnsure(Host host)
    : m_host(host)
{
}

void ArtworkEnsure::bindJob(const Job &job)
{
    m_job = job;
    if (m_job.role.isEmpty())
        m_job.role = kPostcard;
    if (m_host.subjectKey)
        *m_host.subjectKey = m_job.subjectKey;
    if (m_host.subjectId)
        *m_host.subjectId = m_job.subjectId;
    if (m_host.subjectCollection)
        *m_host.subjectCollection = m_job.collection;
    if (m_host.role)
        *m_host.role = m_job.role;
    if (m_host.scope && !m_job.scope.isEmpty())
        *m_host.scope = m_job.scope;
}

void ArtworkEnsure::adoptSubjectKey(const QString &key)
{
    if (key.trimmed().isEmpty())
        return;
    m_job.subjectKey = key;
    if (m_host.subjectKey)
        *m_host.subjectKey = key;
}

QString ArtworkEnsure::ensure(const Job &job)
{
    const Job previous = m_job;
    const bool keepPrimaryPoll = m_polling && previous.primary && !job.primary;
    bindJob(job);
    if (m_job.primary)
        endPoll();

    auto finish = [this, previous, keepPrimaryPoll]() -> QString {
        const QString key = m_job.subjectKey;
        if (keepPrimaryPoll) {
            bindJob(previous);
            m_polling = true;
        }
        return key;
    };

    if (!m_host.baseUrl || m_host.baseUrl->isEmpty() || !m_host.transport
        || !m_host.token || m_host.token->isEmpty()) {
        persistPending();
        return finish();
    }

    const ArtworkReply arts = listArtworks();
    logListResult(arts);
    if (arts.status == 0) {
        persistPending();
        if (m_job.primary) {
            setPrimaryState(m_host, kOffline);
            setPrimaryError(m_host, arts.error);
            logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        }
        return finish();
    }
    if (arts.status != 200) {
        persistPending();
        if (m_job.primary) {
            setPrimaryState(m_host, kFailed);
            setPrimaryError(m_host, QStringLiteral("artwork lookup failed"));
            logStep(QStringLiteral("fail"), QStringLiteral("artwork lookup failed"));
        }
        return finish();
    }

    QJsonObject live;
    QJsonObject inFlight;
    scanRows(itemsOf(arts), &live, &inFlight, nullptr);
    if (!live.isEmpty()) {
        logStep(QStringLiteral("skip-live"), m_job.subjectKey);
        applyLiveRow(live);
        return finish();
    }
    if (!inFlight.isEmpty()) {
        if (!keepPrimaryPoll)
            beginPoll();
        return finish();
    }
    createRequested();
    return finish();
}

void ArtworkEnsure::tick()
{
    if (!m_polling)
        return;

    logStep(QStringLiteral("poll tick"), m_job.subjectKey);
    const ArtworkReply arts = listArtworks();
    logListResult(arts);
    if (arts.status == 0) {
        endPoll();
        if (m_job.primary) {
            setPrimaryState(m_host, kOffline);
            setPrimaryError(m_host, arts.error);
        }
        logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        return;
    }
    if (arts.status != 200) {
        endPoll();
        if (m_job.primary) {
            setPrimaryState(m_host, kFailed);
            setPrimaryError(m_host, QStringLiteral("artwork lookup failed"));
        }
        logStep(QStringLiteral("fail"), QStringLiteral("artwork lookup failed"));
        return;
    }

    QJsonObject live;
    QJsonObject inFlight;
    QJsonObject terminal;
    scanRows(itemsOf(arts), &live, &inFlight, &terminal);

    if (!live.isEmpty()) {
        logStep(QStringLiteral("skip-live"), m_job.subjectKey);
        applyLiveRow(live);
        return;
    }
    if (inFlight.isEmpty() && !terminal.isEmpty()) {
        endPoll();
        if (m_job.primary) {
            setPrimaryState(m_host, kFailed);
            setPrimaryError(m_host, QStringLiteral("artwork failed"));
        }
        logStep(QStringLiteral("fail"), QStringLiteral("artwork failed"));
        return;
    }

    const int interval = m_host.pollIntervalMs ? *m_host.pollIntervalMs : 5000;
    const int timeout = m_host.pollTimeoutMs ? *m_host.pollTimeoutMs : 900000;
    m_pollElapsedMs += interval;
    if (m_pollElapsedMs >= timeout) {
        endPoll();
        if (m_job.primary) {
            setPrimaryState(m_host, kFailed);
            setPrimaryError(m_host, QStringLiteral("poll timeout"));
        }
        logStep(QStringLiteral("fail"), QStringLiteral("poll timeout"));
    }
}

bool ArtworkEnsure::isPolling() const
{
    return m_polling;
}

void ArtworkEnsure::endPoll()
{
    m_polling = false;
    m_pollElapsedMs = 0;
}

ArtworkReply ArtworkEnsure::listArtworks()
{
    QUrlQuery artQuery;
    const QString role = m_job.role.isEmpty() ? kPostcard : m_job.role;
    const QString key = m_job.subjectKey.trimmed();
    const QString id = m_job.subjectId.trimmed();
    QString filter;
    if (!key.isEmpty() && !id.isEmpty()) {
        filter = QStringLiteral("(subject_key = ") + quoteFilter(key)
            + QStringLiteral(" || subject_id = ") + quoteFilter(id)
            + QStringLiteral(") && role = ") + quoteFilter(role);
    } else if (!key.isEmpty()) {
        filter = QStringLiteral("subject_key = ") + quoteFilter(key)
            + QStringLiteral(" && role = ") + quoteFilter(role);
    } else {
        filter = QStringLiteral("subject_id = ") + quoteFilter(id)
            + QStringLiteral(" && role = ") + quoteFilter(role);
    }
    artQuery.addQueryItem(QStringLiteral("filter"), filter);
    QUrl artUrl(*m_host.baseUrl);
    artUrl.setPath(QStringLiteral("/api/collections/artworks/records"));
    artUrl.setQuery(artQuery);
    const QString token = m_host.token ? *m_host.token : QString();
    return m_host.transport->get(artUrl, token);
}

void ArtworkEnsure::applyLiveRow(const QJsonObject &live)
{
    adoptSubjectKey(live.value(QStringLiteral("subject_key")).toString());
    if (m_job.primary)
        endPoll();

    const QString role = m_job.role.isEmpty() ? kPostcard : m_job.role;
    QString fileUrl;
    if (m_host.cacheRoot && !m_host.cacheRoot->isEmpty()) {
        ArtworkCache cache(*m_host.cacheRoot);
        const QString sha = live.value(QStringLiteral("image_sha256")).toString();
        const QString fresh = cache.pathIfFresh(m_job.subjectKey, role, sha);
        if (!fresh.isEmpty()) {
            fileUrl = ArtworkCache::fileUrl(fresh);
            if (m_host.cachedByKey)
                m_host.cachedByKey->insert(m_job.subjectKey, fileUrl);
            if (m_job.primary) {
                if (m_host.cachedFileUrl)
                    *m_host.cachedFileUrl = fileUrl;
                setPrimaryState(m_host, kReady);
                logStep(QStringLiteral("cache write"), QDir::toNativeSeparators(fresh));
                logStep(QStringLiteral("ready"), m_job.subjectKey + QLatin1Char(' ') + fileUrl);
                qInfo().noquote() << QStringLiteral("artwork-ready") << m_job.subjectKey
                                  << fileUrl;
            }
            return;
        }
    }

    const QString file = imageName(live);
    const QString id = live.value(QStringLiteral("id")).toString();
    QUrl fileUrlReq(*m_host.baseUrl);
    fileUrlReq.setPath(QStringLiteral("/api/files/artworks/") + id + QLatin1Char('/')
                       + file);
    QUrl tokenUrl(*m_host.baseUrl);
    tokenUrl.setPath(QStringLiteral("/api/files/token"));
    const QString token = m_host.token ? *m_host.token : QString();
    const ArtworkReply tokenReply =
        m_host.transport->post(tokenUrl, token, QByteArrayLiteral("{}"));
    if (tokenReply.status == 200
        && !objectOf(tokenReply).value(QStringLiteral("token")).toString().isEmpty()) {
        const QString fileToken = objectOf(tokenReply).value(QStringLiteral("token")).toString();
        QUrlQuery query(fileUrlReq.query());
        query.addQueryItem(QStringLiteral("token"), fileToken);
        fileUrlReq.setQuery(query);
        logStep(QStringLiteral("token"), QStringLiteral("ok"));
    } else {
        logStep(QStringLiteral("token"), QStringLiteral("fail"));
    }
    const ArtworkReply dl = m_host.transport->get(fileUrlReq, token);
    logStep(QStringLiteral("download"),
            QStringLiteral("status=%1 bytes=%2").arg(dl.status).arg(dl.body.size()));
    if (dl.status == 0) {
        if (m_job.primary) {
            setPrimaryState(m_host, kOffline);
            setPrimaryError(m_host, dl.error);
        }
        persistPending();
        logStep(QStringLiteral("fail"), QStringLiteral("offline"));
        return;
    }
    if (dl.status != 200 || dl.body.isEmpty()) {
        if (m_job.primary) {
            setPrimaryState(m_host, kFailed);
            setPrimaryError(m_host, QStringLiteral("download failed"));
        }
        logStep(QStringLiteral("fail"), QStringLiteral("download failed"));
        return;
    }
    if (m_host.cacheRoot && !m_host.cacheRoot->isEmpty()) {
        ArtworkCache cache(*m_host.cacheRoot);
        const QString path = cache.write(
            m_job.subjectKey, role, dl.body,
            live.value(QStringLiteral("image_sha256")).toString(),
            id,
            live.value(QStringLiteral("width")).toInt(),
            live.value(QStringLiteral("height")).toInt());
        fileUrl = ArtworkCache::fileUrl(path);
        if (!path.isEmpty())
            logStep(QStringLiteral("cache write"), QDir::toNativeSeparators(path));
    }
    if (m_host.cachedByKey)
        m_host.cachedByKey->insert(m_job.subjectKey, fileUrl);
    if (m_job.primary) {
        if (m_host.cachedFileUrl)
            *m_host.cachedFileUrl = fileUrl;
        setPrimaryState(m_host, kReady);
    }
    logStep(QStringLiteral("ready"), m_job.subjectKey + QLatin1Char(' ') + fileUrl);
    qInfo().noquote() << QStringLiteral("artwork-ready") << m_job.subjectKey
                      << fileUrl;
}

void ArtworkEnsure::beginPoll()
{
    m_polling = true;
    m_pollElapsedMs = 0;
    if (m_job.primary)
        setPrimaryState(m_host, kRequesting);
}

void ArtworkEnsure::createRequested()
{
    if (m_job.primary)
        setPrimaryState(m_host, kRequesting);
    QJsonObject body;
    body.insert(QStringLiteral("scope"), m_job.scope);
    body.insert(QStringLiteral("created_by"), m_host.userId ? *m_host.userId : QString());
    body.insert(QStringLiteral("subject_collection"),
                m_job.collection.isEmpty() ? QStringLiteral("days") : m_job.collection);
    body.insert(QStringLiteral("subject_id"), m_job.subjectId);
    body.insert(QStringLiteral("role"), m_job.role.isEmpty() ? kPostcard : m_job.role);
    body.insert(QStringLiteral("status"), QStringLiteral("requested"));

    QUrl createUrl(*m_host.baseUrl);
    createUrl.setPath(QStringLiteral("/api/collections/artworks/records"));
    const QString token = m_host.token ? *m_host.token : QString();
    const ArtworkReply created = m_host.transport->post(
        createUrl, token, QJsonDocument(body).toJson(QJsonDocument::Compact));
    logStep(QStringLiteral("POST requested"),
            m_job.subjectKey + QLatin1Char(' ') + QString::number(created.status));

    if (created.status == 0) {
        persistPending();
        if (m_job.primary) {
            setPrimaryState(m_host, kOffline);
            setPrimaryError(m_host, created.error);
        }
        return;
    }
    if (uniqueConflict(created)) {
        const ArtworkReply again = listArtworks();
        if (again.status == 0) {
            persistPending();
            if (m_job.primary) {
                setPrimaryState(m_host, kOffline);
                setPrimaryError(m_host, again.error);
            }
            return;
        }
        if (again.status != 200) {
            if (m_job.primary) {
                setPrimaryState(m_host, kFailed);
                setPrimaryError(m_host, QStringLiteral("artwork lookup failed"));
            }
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
        if (m_job.primary) {
            setPrimaryState(m_host, kFailed);
            setPrimaryError(m_host, QStringLiteral("create conflict"));
        }
        return;
    }
    if (created.status != 200 && created.status != 201) {
        persistPending();
        if (m_job.primary) {
            setPrimaryState(m_host, kFailed);
            setPrimaryError(m_host, QStringLiteral("create failed"));
        }
        return;
    }
    adoptSubjectKey(objectOf(created).value(QStringLiteral("subject_key")).toString());
    beginPoll();
}

void ArtworkEnsure::persistPending()
{
    if (!m_host.cacheRoot || m_host.cacheRoot->isEmpty())
        return;
    if (m_job.subjectKey.isEmpty() || m_job.subjectId.isEmpty())
        return;
    QJsonObject request;
    request.insert(QStringLiteral("subject_collection"),
                   m_job.collection.isEmpty() ? QStringLiteral("days") : m_job.collection);
    request.insert(QStringLiteral("subject_id"), m_job.subjectId);
    request.insert(QStringLiteral("role"), m_job.role.isEmpty() ? kPostcard : m_job.role);
    request.insert(QStringLiteral("scope"), m_job.scope);
    request.insert(QStringLiteral("subject_key"), m_job.subjectKey);
    ArtworkCache cache(*m_host.cacheRoot);
    cache.enqueuePending(request);
}

bool ArtworkEnsure::uniqueConflict(const ArtworkReply &reply)
{
    if (reply.status != 400)
        return false;
    return reply.body.contains("validation_not_unique");
}
