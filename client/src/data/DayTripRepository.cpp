#include "DayTripRepository.h"

#include "ArtworkPipelineLog.h"
#include "DayIdentityCache.h"
#include "DayIdentityProject.h"
#include "OccasionCache.h"
#include "OccasionDescriptor.h"
#include "OccasionMapper.h"

#include <QDebug>
#include <QJsonDocument>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

namespace {

QJsonObject objectOf(const ArtworkReply &reply)
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

QJsonArray itemsOf(const ArtworkReply &reply)
{
    return objectOf(reply).value(QStringLiteral("items")).toArray();
}

int indexOfDate(const QVector<DayRow> &days, QDate keep, QDate live)
{
    for (int i = 0; i < days.size(); ++i) {
        if (days.at(i).date == keep)
            return i;
    }
    for (int i = 0; i < days.size(); ++i) {
        if (days.at(i).date == live)
            return i;
    }
    return 0;
}

bool sameOccasionRows(const QVector<Occasion> &a, const QVector<Occasion> &b)
{
    if (a.size() != b.size())
        return false;
    for (int i = 0; i < a.size(); ++i) {
        const Occasion &x = a.at(i);
        const Occasion &y = b.at(i);
        if (x.id != y.id || x.name != y.name || x.note != y.note || x.time != y.time
            || x.clock != y.clock || x.meridiem != y.meridiem || x.critical != y.critical
            || x.eyebrow != y.eyebrow || x.detail != y.detail || x.start != y.start
            || x.dayId != y.dayId || x.kind != y.kind || x.end != y.end
            || x.artworkKey != y.artworkKey)
            return false;
    }
    return true;
}

void logOccasionList(const QString &tag, const QDate &date, int count, const QString &source)
{
    const QString iso = date.isValid() ? date.toString(Qt::ISODate) : QString();
    const QString detail = tag + QLatin1Char(' ') + iso + QLatin1Char(' ')
        + QString::number(count) + QLatin1Char(' ') + source;
    ArtworkPipelineLog::instance().write(QStringLiteral("occasion-list"), detail);
    qInfo().noquote() << QStringLiteral("occasion-list") << detail;
}

TripSnapshot toSnapshot(const DayIdentitySnapshot &identity, Source source, SyncState state)
{
    TripSnapshot snap;
    snap.source = source;
    snap.state = state;
    snap.header.id = identity.trip.id;
    snap.header.name = identity.trip.name;
    snap.header.reservation = identity.trip.reservation;
    snap.header.vehicleName = identity.trip.vehicleName;
    snap.header.start = identity.trip.start;
    snap.header.end = identity.trip.end;
    snap.header.dayCount = identity.trip.dayCount;
    snap.header.liveDate = identity.liveDate;
    snap.header.label.clear();
    snap.header.shipShortName.clear();
    snap.days.reserve(identity.days.size());
    for (const DayIdentityRow &row : identity.days) {
        DayRow day;
        day.id = row.id;
        day.date = row.date;
        day.dayKind = row.kind;
        day.placeName = row.placeName;
        day.country = row.country;
        day.scope = row.scope;
        day.segmentTimeOffsetMin = row.segmentTimeOffsetMin;
        day.portTitle = row.portTitle;
        day.dayNumber = row.dayNumber;
        day.dayCount = identity.trip.dayCount;
        day.liveDate = identity.liveDate;
        day.vehicleName = identity.trip.vehicleName;
        day.label.clear();
        snap.days.append(day);
    }
    if (source == Source::Live && state == SyncState::Ready)
        snap.asOf = QDateTime::currentDateTimeUtc();
    return snap;
}

} // namespace

DayTripRepository::DayTripRepository(IAssetTransport &transport,
                                     ITripRepository *missPath,
                                     TripRepositorySignals *repoSignals,
                                     DayIdentityCache *cache,
                                     OccasionCache *occasionCache)
    : m_missPath(missPath)
    , m_signals(repoSignals)
    , m_cache(cache)
    , m_occasionCache(occasionCache)
    , m_router(transport)
{
    if (m_signals) {
        m_occasionTimer = new QTimer(m_signals);
        m_occasionTimer->setInterval(m_occasionRefreshIntervalMs);
        QObject::connect(m_occasionTimer, &QTimer::timeout, m_signals, [this] {
            refreshVisibleOccasions();
        });
    }
    publishFromMiss(SyncState::Idle, Source::Fixture);
}

DayTripRepository::~DayTripRepository()
{
    if (!m_occasionTimer)
        return;
    m_occasionTimer->stop();
    QObject::disconnect(m_occasionTimer, nullptr, nullptr, nullptr);
}

void DayTripRepository::setBaseUrl(const QString &url)
{
    m_baseUrl = url;
}

void DayTripRepository::setEmail(const QString &email)
{
    m_email = email;
}

void DayTripRepository::setPassword(const QString &password)
{
    m_password = password;
}

void DayTripRepository::setTripId(const QString &id)
{
    m_tripId = id;
}

void DayTripRepository::setReservation(const QString &reservation)
{
    m_reservation = reservation;
}

void DayTripRepository::setLiveDateOverride(const QString &iso)
{
    m_liveOverride = iso;
}

void DayTripRepository::setOccasionRefreshIntervalMs(int ms)
{
    m_occasionRefreshIntervalMs = ms;
    syncOccasionTimer();
}

const TripSnapshot &DayTripRepository::snapshot() const
{
    return m_snapshot;
}

const DayRow *DayTripRepository::visibleDay() const
{
    if (m_snapshot.selectedIndex < 0
        || m_snapshot.selectedIndex >= m_snapshot.days.size())
        return nullptr;
    return &m_snapshot.days.at(m_snapshot.selectedIndex);
}

QVector<Occasion> DayTripRepository::occasions() const
{
    const DayRow *day = visibleDay();
    if (!day)
        return {};
    const QDate date = day->date;
    if (configured() && m_occasionResolved.contains(date))
        return m_occasionMapped.value(date);
    if (!m_missPath)
        return {};
    const DayRow *fx = m_missPath->visibleDay();
    if (fx && fx->date == date)
        return m_missPath->occasions();
    return {};
}

bool DayTripRepository::selectDate(QDate date)
{
    if (m_hasOverlay) {
        int idx = -1;
        for (int i = 0; i < m_snapshot.days.size(); ++i) {
            if (m_snapshot.days.at(i).date == date) {
                idx = i;
                break;
            }
        }
        if (idx < 0) {
            if (m_missPath)
                m_missPath->selectDate(date);
            return false;
        }
        const bool same = idx == m_snapshot.selectedIndex;
        m_snapshot.selectedIndex = idx;
        if (m_missPath)
            m_missPath->selectDate(date);
        if (same)
            return true;
        emitChanged();
        maybeFetchVisibleOccasions(false);
        return true;
    }
    if (!m_missPath)
        return false;
    const bool ok = m_missPath->selectDate(date);
    if (ok)
        publishFromMiss(m_snapshot.state, m_snapshot.source);
    return ok;
}

bool DayTripRepository::selectPrevDay()
{
    if (!m_hasOverlay) {
        if (!m_missPath)
            return false;
        const bool ok = m_missPath->selectPrevDay();
        if (ok)
            publishFromMiss(m_snapshot.state, m_snapshot.source);
        return ok;
    }
    if (m_snapshot.selectedIndex <= 0)
        return false;
    --m_snapshot.selectedIndex;
    syncMissDate();
    emitChanged();
    maybeFetchVisibleOccasions(false);
    return true;
}

bool DayTripRepository::selectNextDay()
{
    if (!m_hasOverlay) {
        if (!m_missPath)
            return false;
        const bool ok = m_missPath->selectNextDay();
        if (ok)
            publishFromMiss(m_snapshot.state, m_snapshot.source);
        return ok;
    }
    if (m_snapshot.selectedIndex + 1 >= m_snapshot.days.size())
        return false;
    ++m_snapshot.selectedIndex;
    syncMissDate();
    emitChanged();
    maybeFetchVisibleOccasions(false);
    return true;
}

bool DayTripRepository::selectLiveDay()
{
    if (!m_hasOverlay) {
        if (!m_missPath)
            return false;
        const bool ok = m_missPath->selectLiveDay();
        if (ok)
            publishFromMiss(m_snapshot.state, m_snapshot.source);
        return ok;
    }
    QDate live = m_snapshot.header.liveDate;
    if (!live.isValid() && !m_snapshot.days.isEmpty())
        live = m_snapshot.days.first().date;
    return selectDate(live);
}

void DayTripRepository::refresh()
{
    if (!configured()) {
        m_inFlight = false;
        m_hasOverlay = false;
        m_occasionMapped.clear();
        m_occasionResolved.clear();
        m_occasionInFlight.clear();
        syncOccasionTimer();
        publishFromMiss(SyncState::Idle, Source::Fixture);
        const DayRow *day = visibleDay();
        logOccasionList(QStringLiteral("idle"), day ? day->date : QDate(),
                        occasions().size(),
                        occasions().isEmpty() ? QStringLiteral("idle")
                                              : QStringLiteral("fixture"));
        return;
    }
    if (m_inFlight)
        return;

    m_inFlight = true;
    loadOccasionCache();
    if (!m_hasOverlay && m_cache) {
        DayIdentitySnapshot cached;
        if (m_cache->read(&cached) && !cached.days.isEmpty())
            publishIdentity(cached, Source::LastGood, SyncState::Checking);
        else
            publishFromMiss(SyncState::Checking, Source::Fixture);
    } else if (m_hasOverlay) {
        m_snapshot.state = SyncState::Checking;
        emitChanged();
    } else {
        publishFromMiss(SyncState::Checking, Source::Fixture);
    }
    fetchAuth();
}

Source DayTripRepository::source() const
{
    return m_snapshot.source;
}

SyncState DayTripRepository::state() const
{
    return m_snapshot.state;
}

QDateTime DayTripRepository::asOf() const
{
    return m_snapshot.asOf;
}

RepoError DayTripRepository::lastError() const
{
    return m_snapshot.lastError;
}

bool DayTripRepository::isChecklistMember() const
{
    return m_missPath && m_missPath->isChecklistMember();
}

bool DayTripRepository::canEditChecklist() const
{
    return m_missPath && m_missPath->canEditChecklist();
}

QString DayTripRepository::enqueue(const FieldWrite &write)
{
    if (!m_missPath)
        return {};
    const QString id = m_missPath->enqueue(write);
    emitChanged();
    return id;
}

QVector<WriteReceipt> DayTripRepository::pending() const
{
    return m_missPath ? m_missPath->pending() : QVector<WriteReceipt>{};
}

bool DayTripRepository::configured() const
{
    return !m_baseUrl.isEmpty() && !m_password.isEmpty();
}

void DayTripRepository::emitChanged()
{
    if (m_signals)
        emit m_signals->changed();
}

void DayTripRepository::publishFromMiss(SyncState state, Source source)
{
    if (m_missPath)
        m_snapshot = m_missPath->snapshot();
    else
        m_snapshot = TripSnapshot{};
    m_snapshot.source = source;
    m_snapshot.state = state;
    m_snapshot.asOf = QDateTime();
    if (state == SyncState::Offline)
        m_snapshot.lastError = {QStringLiteral("offline"), {}, {}};
    else if (state == SyncState::Failed)
        m_snapshot.lastError = {QStringLiteral("failed"), {}, {}};
    else
        m_snapshot.lastError = {};
    m_hasOverlay = false;
    emitChanged();
}

void DayTripRepository::publishIdentity(const DayIdentitySnapshot &identity, Source source,
                                        SyncState state)
{
    QDate keep;
    if (const DayRow *day = visibleDay())
        keep = day->date;
    DayIdentitySnapshot projected = identity;
    projected.liveDate = resolveLiveDate(identity);
    m_snapshot = toSnapshot(projected, source, state);
    m_hasOverlay = true;
    m_snapshot.selectedIndex = indexOfDate(m_snapshot.days, keep, m_snapshot.header.liveDate);
    if (state != SyncState::Ready)
        m_snapshot.asOf = QDateTime();
    m_snapshot.lastError = {};
    if (m_missPath) {
        m_snapshot.isChecklistMember = m_missPath->isChecklistMember();
        m_snapshot.canEditChecklist = m_missPath->canEditChecklist();
        const TripSnapshot &miss = m_missPath->snapshot();
        m_snapshot.artworkByKey = miss.artworkByKey;
        m_snapshot.captionByDate = miss.captionByDate;
    }
    syncMissDate();
    emitChanged();
}

void DayTripRepository::syncMissDate()
{
    const DayRow *day = visibleDay();
    if (m_missPath && day)
        m_missPath->selectDate(day->date);
}

QDate DayTripRepository::resolveLiveDate(const DayIdentitySnapshot &identity) const
{
    const QDate over = parsePbDate(m_liveOverride);
    if (over.isValid())
        return over;
    if (m_missPath) {
        const QDate fx = m_missPath->snapshot().header.liveDate;
        if (fx.isValid())
            return fx;
    }
    if (identity.liveDate.isValid())
        return identity.liveDate;
    if (!identity.days.isEmpty())
        return identity.days.first().date;
    return {};
}

void DayTripRepository::finishFail(SyncState state)
{
    m_inFlight = false;
    if (m_hasOverlay) {
        m_snapshot.source = Source::LastGood;
        m_snapshot.state = state;
        if (state == SyncState::Offline)
            m_snapshot.lastError = {QStringLiteral("offline"), {}, {}};
        else
            m_snapshot.lastError = {QStringLiteral("failed"), {}, {}};
        emitChanged();
        return;
    }
    publishFromMiss(state, Source::Fixture);
}

void DayTripRepository::completeLive(const QJsonObject &tripJson, const QJsonArray &dayItems,
                                     const QJsonArray &segmentItems)
{
    DayIdentitySnapshot identity =
        projectSnapshot(tripJson, dayItems, segmentItems, QDate());
    identity.liveDate = resolveLiveDate(identity);
    if (m_cache)
        m_cache->write(identity);
    publishIdentity(identity, Source::Live, SyncState::Ready);
    m_inFlight = false;
    maybeFetchVisibleOccasions(true);
    syncOccasionTimer();
}

void DayTripRepository::fetchAuth()
{
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/users/auth-with-password"));
    QJsonObject body;
    body.insert(QStringLiteral("identity"),
                m_email.isEmpty() ? QStringLiteral("artwork-client@tripplanner.local")
                                  : m_email);
    body.insert(QStringLiteral("password"), m_password);
    m_router.post(
        url, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this](const ArtworkReply &reply) {
            if (reply.status == 0) {
                finishFail(SyncState::Offline);
                return;
            }
            if (reply.status != 200) {
                m_token.clear();
                finishFail(SyncState::Failed);
                return;
            }
            m_token = objectOf(reply).value(QStringLiteral("token")).toString();
            if (m_token.isEmpty()) {
                finishFail(SyncState::Failed);
                return;
            }
            fetchTrip();
        });
}

void DayTripRepository::fetchTrip()
{
    if (!m_tripId.isEmpty()) {
        QUrl url(m_baseUrl);
        url.setPath(QStringLiteral("/api/collections/trips/records/") + m_tripId);
        m_router.get(url, m_token, [this](const ArtworkReply &reply) {
            if (reply.status == 0) {
                finishFail(SyncState::Offline);
                return;
            }
            if (reply.status != 200) {
                finishFail(SyncState::Failed);
                return;
            }
            const QJsonObject rec = objectOf(reply);
            if (rec.value(QStringLiteral("id")).toString().isEmpty()) {
                finishFail(SyncState::Failed);
                return;
            }
            fetchDays(rec);
        });
        return;
    }

    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/trips/records"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("sort"), QStringLiteral("+start"));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    url.setQuery(query);
    m_router.get(url, m_token, [this](const ArtworkReply &reply) {
        if (reply.status == 0) {
            finishFail(SyncState::Offline);
            return;
        }
        if (reply.status != 200) {
            finishFail(SyncState::Failed);
            return;
        }
        const QJsonArray items = itemsOf(reply);
        QJsonObject picked;
        if (!m_reservation.isEmpty()) {
            for (const QJsonValue &value : items) {
                const QJsonObject row = value.toObject();
                if (row.value(QStringLiteral("reservation")).toString() == m_reservation) {
                    picked = row;
                    break;
                }
            }
            if (picked.value(QStringLiteral("id")).toString().isEmpty()) {
                finishFail(SyncState::Failed);
                return;
            }
        } else if (items.size() == 1) {
            picked = items.at(0).toObject();
        } else {
            finishFail(SyncState::Failed);
            return;
        }
        if (picked.value(QStringLiteral("id")).toString().isEmpty()) {
            finishFail(SyncState::Failed);
            return;
        }
        fetchDays(picked);
    });
}

void DayTripRepository::fetchDays(const QJsonObject &tripJson)
{
    const QString id = tripJson.value(QStringLiteral("id")).toString();
    listPages(QStringLiteral("days"), tripFilter(id), QStringLiteral("+date"), false,
              [this, tripJson](bool ok, bool offline, const QJsonArray &items) {
                  if (!ok) {
                      finishFail(offline ? SyncState::Offline : SyncState::Failed);
                      return;
                  }
                  if (items.isEmpty()) {
                      finishFail(SyncState::Failed);
                      return;
                  }
                  fetchSegments(tripJson, items);
              });
}

void DayTripRepository::fetchSegments(const QJsonObject &tripJson, const QJsonArray &dayItems)
{
    const QString id = tripJson.value(QStringLiteral("id")).toString();
    listPages(QStringLiteral("segments"), tripFilter(id), QStringLiteral("+start"), true,
              [this, tripJson, dayItems](bool, bool, const QJsonArray &items) {
                  completeLive(tripJson, dayItems, items);
              });
}

void DayTripRepository::listPages(
    const QString &collection, const QString &filter, const QString &sort, bool bestEffort,
    std::function<void(bool ok, bool offline, const QJsonArray &items)> done)
{
    getPage(collection, filter, sort, bestEffort, 1, QJsonArray(), std::move(done));
}

void DayTripRepository::getPage(
    const QString &collection, const QString &filter, const QString &sort, bool bestEffort,
    int page, QJsonArray acc,
    std::function<void(bool ok, bool offline, const QJsonArray &items)> done)
{
    QUrl url(m_baseUrl);
    url.setPath(QStringLiteral("/api/collections/") + collection
                + QStringLiteral("/records"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"), filter);
    query.addQueryItem(QStringLiteral("sort"), sort);
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    query.addQueryItem(QStringLiteral("page"), QString::number(page));
    url.setQuery(query);
    m_router.get(url, m_token,
                 [this, collection, filter, sort, bestEffort, page, acc, done](
                     const ArtworkReply &reply) mutable {
                     if (reply.status == 0) {
                         if (bestEffort)
                             done(true, false, QJsonArray());
                         else
                             done(false, true, QJsonArray());
                         return;
                     }
                     if (reply.status != 200) {
                         if (bestEffort)
                             done(true, false, QJsonArray());
                         else
                             done(false, false, QJsonArray());
                         return;
                     }
                     const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
                     if (!doc.isObject()) {
                         if (bestEffort)
                             done(true, false, QJsonArray());
                         else
                             done(false, false, QJsonArray());
                         return;
                     }
                     const QJsonObject obj = doc.object();
                     const QJsonArray items = obj.value(QStringLiteral("items")).toArray();
                     for (const QJsonValue &value : items)
                         acc.append(value);
                     int totalPages = obj.value(QStringLiteral("totalPages")).toInt(1);
                     if (totalPages < 1)
                         totalPages = 1;
                     if (page < totalPages && page < 100) {
                         getPage(collection, filter, sort, bestEffort, page + 1, acc, done);
                         return;
                     }
                     done(true, false, acc);
                 });
}

QString DayTripRepository::tripFilter(const QString &id) const
{
    QString escaped = id;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QStringLiteral("trip=\"") + escaped + QLatin1Char('"');
}

QString DayTripRepository::dayFilter(const QString &id) const
{
    QString escaped = id;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QStringLiteral("day = \"") + escaped + QLatin1Char('"');
}

void DayTripRepository::loadOccasionCache()
{
    if (!m_occasionCache)
        return;
    QJsonObject root;
    if (!m_occasionCache->read(&root))
        return;
    m_occasionMapped.clear();
    m_occasionResolved.clear();
    for (auto it = root.begin(); it != root.end(); ++it) {
        if (it.key() == QLatin1String("mapper_version"))
            continue;
        const QDate date = QDate::fromString(it.key(), Qt::ISODate);
        if (!date.isValid())
            continue;
        if (!it.value().isObject())
            continue;
        const QJsonObject day = it.value().toObject();
        const QString dayId = day.value(QStringLiteral("day_id")).toString();
        const QJsonArray items = day.value(QStringLiteral("items")).toArray();
        m_occasionMapped.insert(date, mapOccasionItems(items, dayId));
        m_occasionResolved.insert(date);
    }
    emitChanged();
    if (const DayRow *day = visibleDay()) {
        if (m_occasionResolved.contains(day->date))
            logOccasionList(QStringLiteral("cache"), day->date,
                            m_occasionMapped.value(day->date).size(),
                            QStringLiteral("cache"));
    }
}

void DayTripRepository::maybeFetchVisibleOccasions(bool force)
{
    const DayRow *day = visibleDay();
    if (!day)
        return;
    fetchOccasionsFor(day->id, day->date, true, force);
}

void DayTripRepository::fetchOccasionsFor(const QString &dayId, const QDate &date,
                                          bool visible, bool force)
{
    if (!configured() || dayId.isEmpty() || !date.isValid())
        return;
    if (m_occasionInFlight.contains(date))
        return;
    if (!force && m_occasionResolved.contains(date))
        return;
    m_occasionInFlight.insert(date);
    listPages(QString(kOccasionDescriptor.name), dayFilter(dayId),
              QStringLiteral("+start"), false,
              [this, date, dayId, visible](bool ok, bool offline, const QJsonArray &items) {
                  applyOccasionReply(date, dayId, ok, offline, items, visible);
              });
}

void DayTripRepository::applyOccasionReply(const QDate &date, const QString &dayId, bool ok,
                                           bool offline, const QJsonArray &items, bool visible)
{
    m_occasionInFlight.remove(date);
    const bool nowVisible = visibleDay() && visibleDay()->date == date;
    if (!ok) {
        if (visible) {
            logOccasionList(offline ? QStringLiteral("offline") : QStringLiteral("failed"),
                            date, m_occasionMapped.value(date).size(),
                            m_occasionResolved.contains(date) ? QStringLiteral("cache")
                                                              : QStringLiteral("live"));
            prefetchOtherOccasions();
        }
        return;
    }
    const bool wasResolved = m_occasionResolved.contains(date);
    const QVector<Occasion> previous = m_occasionMapped.value(date);
    if (m_occasionCache)
        m_occasionCache->upsertDay(date.toString(Qt::ISODate), dayId, items);
    const QVector<Occasion> mapped = mapOccasionItems(items, dayId);
    m_occasionMapped.insert(date, mapped);
    m_occasionResolved.insert(date);
    if (nowVisible && (!wasResolved || !sameOccasionRows(previous, mapped)))
        emitChanged();
    if (visible) {
        logOccasionList(mapped.isEmpty() ? QStringLiteral("empty") : QStringLiteral("ready"),
                        date, mapped.size(), QStringLiteral("live"));
        prefetchOtherOccasions();
    }
}

void DayTripRepository::prefetchOtherOccasions()
{
    const DayRow *visible = visibleDay();
    const QDate visibleDate = visible ? visible->date : QDate();
    int issued = 0;
    for (const DayRow &day : m_snapshot.days) {
        if (issued >= 17) break;
        if (day.id.isEmpty() || !day.date.isValid())
            continue;
        if (day.date == visibleDate)
            continue;
        if (m_occasionInFlight.contains(day.date) || m_occasionResolved.contains(day.date))
            continue;
        fetchOccasionsFor(day.id, day.date, false, false);
        ++issued;
    }
}

void DayTripRepository::refreshVisibleOccasions()
{
    if (!configured())
        return;
    const DayRow *day = visibleDay();
    if (!day || day->id.isEmpty())
        return;
    fetchOccasionsFor(day->id, day->date, true, true);
}

void DayTripRepository::syncOccasionTimer()
{
    if (!m_occasionTimer)
        return;
    if (!configured() || m_occasionRefreshIntervalMs <= 0) {
        m_occasionTimer->stop();
        return;
    }
    m_occasionTimer->setInterval(m_occasionRefreshIntervalMs);
    m_occasionTimer->start();
}
