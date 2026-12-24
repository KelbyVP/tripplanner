#include "CatalogRemote.h"

#include "ArtworkEnsure.h"
#include "AssetAuthenticator.h"
#include "AssetDescriptor.h"
#include "AssetLoginPool.h"
#include "AssetReplyRouter.h"
#include "CurrencyConverterService.h"
#include "OnboardingService.h"
#include "PasswordGrant.h"
#include "RecordId.h"
#include "conflict/ContestedSheetModel.h"
#include "store/CatalogSyncMarks.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QUrlQuery>
#include <QVariantMap>

namespace {

bool replyFailed(const ArtworkReply &reply, QString *why)
{
    if (reply.status != 0 && reply.status < 400)
        return false;
    if (why)
        *why = reply.error.isEmpty() ? QStringLiteral("HTTP %1").arg(reply.status) : reply.error;
    return true;
}

bool listPageFailed(const ArtworkReply &reply, QString *why)
{
    if (reply.status >= 200 && reply.status < 300)
        return false;
    if (why)
        *why = reply.error.isEmpty() ? QStringLiteral("HTTP %1").arg(reply.status) : reply.error;
    return true;
}

QDate parsePbIsoDate(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.size() < 10)
        return {};
    return QDate::fromString(trimmed.left(10), Qt::ISODate);
}

template <typename Entry>
bool scopeReloaded(const QString &scope, QString *knownScope, QSet<QString> *knownIds,
                   const QVector<Entry> &entries)
{
    if (scope == *knownScope)
        return false;
    *knownScope = scope;
    knownIds->clear();
    for (const Entry &entry : entries)
        knownIds->insert(entry.id);
    return true;
}

bool catalogRemoteWins(bool localExists, bool sameContent, bool dirty, bool tombstoned,
                       bool awaitingEcho, const QString &localUpdated,
                       const QString &remoteUpdated)
{
    if (tombstoned)
        return false;
    if (!localExists || sameContent)
        return true;
    if (dirty || awaitingEcho)
        return false;
    if (remoteUpdated.isEmpty())
        return false;
    if (localUpdated.isEmpty())
        return true;
    return remoteUpdated > localUpdated;
}

bool holdLegacyRow(CatalogSyncMarks marks, const QString &id, bool exists, bool sameContent,
                   const QString &remoteUpdated)
{
    if (!exists || !marks.legacy(id))
        return false;
    marks.resolveLegacySeen(id, sameContent, remoteUpdated);
    return true;
}

void finishLegacyPull(CatalogSyncMarks marks, const QStringList &localIds,
                      const QSet<QString> &remoteIds)
{
    for (const QString &id : localIds) {
        if (remoteIds.contains(id) || !marks.legacy(id))
            continue;
        marks.resolveLegacyMissing(id);
    }
}

bool settleCatalogWrite(CatalogSyncMarks marks, const QString &id, int generation, bool update,
                        const ArtworkReply &reply)
{
    QString why;
    const bool ok = !replyFailed(reply, &why);
    if (ok) {
        const QString updated = QJsonDocument::fromJson(reply.body).object()
                                    .value(QStringLiteral("updated"))
                                    .toString();
        marks.ackIfGeneration(id, generation, updated);
        return marks.tombstoned(id)
            || (marks.dirty(id) && marks.generation(id) != generation);
    }
    if (!update && reply.status == 400) {
        marks.noteServerHasRow(id);
        return marks.dirty(id) && !marks.tombstoned(id);
    }
    return false;
}

QString inflightKey(QChar kind, const QString &id)
{
    return QString(kind) + QLatin1Char(':') + id;
}

template <typename Entry>
QSet<QString> snapshotCleanAckedIds(const QVector<Entry> &entries, CatalogSyncMarks marks)
{
    QSet<QString> out;
    for (const Entry &entry : entries) {
        if (entry.id.isEmpty())
            continue;
        if (marks.acked(entry.id) && !marks.dirty(entry.id)
            && !marks.tombstoned(entry.id) && !marks.legacy(entry.id)) {
            out.insert(entry.id);
        }
    }
    return out;
}

void reportCatalogConflictToSheet(const QString &collection, const QString &id,
                                  const QString &remoteUpdated,
                                  const QJsonObject &localComparable,
                                  const QJsonObject &remoteComparable,
                                  const QJsonObject &rawRemote)
{
    ContestedSheetModel *sheet = ContestedSheetModel::installed();
    if (!sheet)
        return;

    QSet<QString> allKeys;
    for (auto it = localComparable.constBegin(); it != localComparable.constEnd(); ++it)
        allKeys.insert(it.key());
    for (auto it = remoteComparable.constBegin(); it != remoteComparable.constEnd(); ++it)
        allKeys.insert(it.key());

    QStringList contested;
    QJsonArray conflicts;
    const QString entityRef = collection + QLatin1Char('/') + id;
    QString remoteBy = rawRemote.value(QStringLiteral("updated_by")).toString().trimmed();
    if (remoteBy.isEmpty())
        remoteBy = rawRemote.value(QStringLiteral("created_by")).toString().trimmed();
    if (remoteBy.isEmpty())
        remoteBy = QStringLiteral("co-traveler");
    const QString localAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);

    for (const QString &field : allKeys) {
        if (field == QLatin1String("id") || field == QLatin1String("tripId")
            || field == QLatin1String("trip") || field == QLatin1String("fixtureKey")
            || field == QLatin1String("scope")) {
            continue;
        }
        const QJsonValue localVal = localComparable.value(field);
        const QJsonValue remoteVal = remoteComparable.value(field);
        if (localVal == remoteVal)
            continue;
        contested.append(field);

        QJsonObject vLocal;
        vLocal.insert(QStringLiteral("field"), field);
        vLocal.insert(QStringLiteral("by"), QStringLiteral("this device"));
        vLocal.insert(QStringLiteral("at"), localAt);
        vLocal.insert(QStringLiteral("value"), localVal);

        QJsonObject vRemote;
        vRemote.insert(QStringLiteral("field"), field);
        vRemote.insert(QStringLiteral("by"), remoteBy);
        vRemote.insert(QStringLiteral("at"), remoteUpdated);
        vRemote.insert(QStringLiteral("value"), remoteVal);

        QJsonObject conflictRow;
        conflictRow.insert(QStringLiteral("entity_ref"), entityRef);
        conflictRow.insert(QStringLiteral("field"), field);
        conflictRow.insert(QStringLiteral("resolution"), QString());
        conflictRow.insert(QStringLiteral("versions"), QJsonArray{vLocal, vRemote});
        conflicts.append(conflictRow);
    }
    if (contested.isEmpty())
        return;

    contested.sort();
    QJsonObject row = remoteComparable;
    row.insert(QStringLiteral("id"), id);
    row.insert(QStringLiteral("rev"), rawRemote.value(QStringLiteral("rev")).toInt(1));
    row.insert(QStringLiteral("contested_fields"), QJsonArray::fromStringList(contested));
    sheet->load(collection, row, conflicts);
}

QJsonObject occasionComparable(const DayEventEntry &ev)
{
    return QJsonObject{
        {QStringLiteral("date"), ev.date.toString(Qt::ISODate)},
        {QStringLiteral("start"), ev.start},
        {QStringLiteral("label"), ev.name},
        {QStringLiteral("note"), ev.note},
        {QStringLiteral("detail"), ev.detail},
        {QStringLiteral("kind"), ev.kind},
    };
}

QJsonObject expenseComparable(const ExpenseEntry &ex)
{
    return QJsonObject{
        {QStringLiteral("date"), ex.date.toString(Qt::ISODate)},
        {QStringLiteral("amount"), ex.amount},
        {QStringLiteral("currency"), ex.currency},
        {QStringLiteral("note"), ex.note},
        {QStringLiteral("split_rule"), ex.splitRule},
    };
}

} // namespace

CatalogRemote::CatalogRemote(QObject *parent)
    : QObject(parent)
{
}

CatalogRemote::~CatalogRemote() = default;

void CatalogRemote::setTransport(IAssetTransport *transport)
{
    m_router.reset();
    if (transport) {
        m_router = std::make_unique<AssetReplyRouter>(*transport);
        m_router->setDeviceIdProvider([] { return OnboardingService::storedDeviceId(); });
        m_router->setUnauthorizedRefreshHandler(
            [this](const QString &failedBearer,
                   std::function<void(const QString &freshBearer)> done) {
                if (!m_password.isEmpty() && m_pool) {
                    if (done)
                        done(QString());
                    return;
                }
                AssetAuthenticator::refreshBearer(
                    *m_router, m_baseUrl, failedBearer,
                    [this, done = std::move(done)](const QString &newToken, const QString &,
                                                   int status, const QString &) {
                        if (status == 200 && !newToken.isEmpty())
                            m_refreshedBearer = newToken;
                        if (done)
                            done(status == 200 ? newToken : QString());
                    });
            });
    }
}

void CatalogRemote::setLoginPool(AssetLoginPool *pool)
{
    m_pool = pool;
}

void CatalogRemote::setBaseUrl(const QString &baseUrl)
{
    m_baseUrl = baseUrl.trimmed();
    m_cachedScopeId.clear();
    m_availableScopes.clear();
}

void CatalogRemote::setIdentity(const QString &email, const QString &password)
{
    m_email = email.trimmed();
    m_password = password;
}

void CatalogRemote::setBearerFallback(std::function<QString()> fn)
{
    m_bearerFallback = std::move(fn);
    m_refreshedBearer.clear();
}

void CatalogRemote::setScopeFallback(std::function<QString()> fn)
{
    m_scopeFallback = std::move(fn);
}

void CatalogRemote::setPersonalScopeHint(std::function<QString()> fn)
{
    m_personalScopeHint = std::move(fn);
}

void CatalogRemote::setActiveWriteScope(const QString &scopeId)
{
    m_activeWriteScopeId = scopeId.trimmed();
    m_cachedScopeId.clear();
}

bool CatalogRemote::hasEndpoint() const
{
    return !m_baseUrl.isEmpty() && m_router != nullptr;
}

QString CatalogRemote::tripScopeFor(const QString &tripId) const
{
    return m_tripScopeByTripId.value(tripId).trimmed();
}

bool CatalogRemote::isContestedHold(const QString &key, int currentGen) const
{
    auto it = m_contestedGeneration.constFind(key);
    return it != m_contestedGeneration.constEnd() && it.value() == currentGen;
}

bool CatalogRemote::checkPatchConflict(const QString &collection, const QString &key,
                                       const QString &id, int currentGen,
                                       const QString &baselineUpdated,
                                       const QJsonObject &localComparable)
{
    if (baselineUpdated.isEmpty())
        return false;
    const QString seenUpdated = m_lastSeenRemoteUpdated.value(key);
    if (seenUpdated.isEmpty() || seenUpdated <= baselineUpdated)
        return false;
    const QJsonObject remoteComparable = m_lastSeenRemoteComparable.value(key);
    if (remoteComparable.isEmpty() || remoteComparable == localComparable)
        return false;

    m_contestedGeneration.insert(key, currentGen);
    reportCatalogConflictToSheet(collection, id, seenUpdated, localComparable,
                                 remoteComparable, m_lastSeenRemoteRaw.value(key));
    return true;
}

void CatalogRemote::notePullConflict(const QString &collection, const QString &key,
                                     const QString &id, int currentGen,
                                     const QString &remoteUpdated,
                                     const QJsonObject &localComparable,
                                     const QJsonObject &remoteComparable,
                                     const QJsonObject &rawRemote)
{
    m_contestedGeneration.insert(key, currentGen);
    reportCatalogConflictToSheet(collection, id, remoteUpdated, localComparable,
                                 remoteComparable, rawRemote);
}

void CatalogRemote::noteDeletionConflict(const QString &collection, const QString &key,
                                         const QString &id, int currentGen)
{
    if (isContestedHold(key, currentGen))
        return;
    m_contestedGeneration.insert(key, currentGen);
    reportCatalogConflictToSheet(collection, id, QString(),
                                 QJsonObject{{QStringLiteral("__deleted"), false}},
                                 QJsonObject{{QStringLiteral("__deleted"), true}},
                                 QJsonObject{});
}

void CatalogRemote::syncStoreSnapshots()
{
    m_knownTripIds.clear();
    if (m_trips) {
        m_knownTripScope = m_trips->scopeId();
        for (const TripCatalogEntry &t : m_trips->trips())
            m_knownTripIds.insert(t.id);
    }
    m_knownSegmentIds.clear();
    if (m_segments) {
        m_knownSegmentScope = m_segments->scopeId();
        for (const SegmentCatalogEntry &s : m_segments->segments())
            m_knownSegmentIds.insert(s.id);
    }
    m_knownEventIds.clear();
    if (m_events) {
        m_knownEventScope = m_events->scopeId();
        for (const DayEventEntry &e : m_events->events())
            m_knownEventIds.insert(e.id);
    }
    m_knownExpenseIds.clear();
    if (m_expenses) {
        m_knownExpenseScope = m_expenses->scopeId();
        for (const ExpenseEntry &ex : m_expenses->expenses())
            m_knownExpenseIds.insert(ex.id);
    }
}

void CatalogRemote::bindStores(TripCatalogStore *trips, SegmentCatalogStore *segments,
                               DayEventStore *events, ExpenseStore *expenses)
{
    if (m_trips)
        disconnect(m_trips, nullptr, this, nullptr);
    if (m_segments)
        disconnect(m_segments, nullptr, this, nullptr);
    if (m_events)
        disconnect(m_events, nullptr, this, nullptr);
    if (m_expenses)
        disconnect(m_expenses, nullptr, this, nullptr);

    m_trips = trips;
    m_segments = segments;
    m_events = events;
    m_expenses = expenses;
    syncStoreSnapshots();

    if (m_trips) {
        connect(m_trips, &TripCatalogStore::tripsChanged, this, [this]() {
            if (m_applyingRemote || !m_trips)
                return;
            const QVector<TripCatalogEntry> entries = m_trips->trips();
            if (scopeReloaded(m_trips->scopeId(), &m_knownTripScope, &m_knownTripIds, entries)) {
                pushOutstandingTrips();
                return;
            }
            QSet<QString> current;
            for (const TripCatalogEntry &t : entries)
                current.insert(t.id);
            m_knownTripIds = current;
            pushOutstandingTrips();
        });
    }
    if (m_segments) {
        connect(m_segments, &SegmentCatalogStore::segmentsChanged, this, [this]() {
            if (m_applyingRemote || !m_segments)
                return;
            const QVector<SegmentCatalogEntry> entries = m_segments->segments();
            if (scopeReloaded(m_segments->scopeId(), &m_knownSegmentScope, &m_knownSegmentIds,
                              entries)) {
                pushOutstandingSegments();
                return;
            }
            QSet<QString> current;
            for (const SegmentCatalogEntry &s : entries)
                current.insert(s.id);
            m_knownSegmentIds = current;
            pushOutstandingSegments();
        });
    }
    if (m_events) {
        connect(m_events, &DayEventStore::eventsChanged, this, [this]() {
            if (m_applyingRemote || !m_events)
                return;
            const QVector<DayEventEntry> entries = m_events->events();
            if (scopeReloaded(m_events->scopeId(), &m_knownEventScope, &m_knownEventIds, entries)) {
                pushOutstandingEvents();
                return;
            }
            QSet<QString> current;
            for (const DayEventEntry &e : entries)
                current.insert(e.id);
            m_knownEventIds = current;
            pushOutstandingEvents();
        });
    }
    if (m_expenses) {
        connect(m_expenses, &ExpenseStore::expensesChanged, this, [this]() {
            if (m_applyingRemote || !m_expenses)
                return;
            const QVector<ExpenseEntry> entries = m_expenses->expenses();
            if (scopeReloaded(m_expenses->scopeId(), &m_knownExpenseScope, &m_knownExpenseIds,
                              entries)) {
                pushOutstandingExpenses();
                return;
            }
            QSet<QString> current;
            for (const ExpenseEntry &ex : entries)
                current.insert(ex.id);
            m_knownExpenseIds = current;
            pushOutstandingExpenses();
        });
    }
}

void CatalogRemote::withAuth(
    std::function<void(const QString &bearer, bool ok, const QString &error)> next)
{
    if (!hasEndpoint()) {
        if (next)
            next({}, false, QStringLiteral("no endpoint"));
        return;
    }
    if (m_password.isEmpty() || !m_pool) {
        const QString jwt = !m_refreshedBearer.isEmpty()
            ? m_refreshedBearer
            : (m_bearerFallback ? m_bearerFallback().trimmed() : QString());
        if (jwt.isEmpty()) {
            if (next)
                next({}, false, QStringLiteral("not authenticated"));
            return;
        }
        if (AssetAuthenticator::bearerNeedsRefresh(jwt)) {
            const QPointer<CatalogRemote> self(this);
            AssetAuthenticator::refreshBearer(
                *m_router, m_baseUrl, jwt,
                [self, next](const QString &newToken, const QString &,
                             int status, const QString &err) {
                    if (!self || status != 200 || newToken.isEmpty()) {
                        if (next)
                            next({}, false, err.isEmpty() ? QStringLiteral("token refresh failed") : err);
                        return;
                    }
                    self->m_refreshedBearer = newToken;
                    if (next)
                        next(newToken, true, {});
                });
            return;
        }
        if (next)
            next(jwt, true, {});
        return;
    }

    AssetLogin &login = m_pool->loginFor(m_baseUrl, m_email, m_password);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    if (login.session.authenticated(now)) {
        if (next)
            next(login.session.token(now), true, {});
        return;
    }
    if (!login.gate.join([&login, next](bool ok) {
            if (!next)
                return;
            if (!ok) {
                next({}, false, login.error.isEmpty() ? QStringLiteral("login failed") : login.error);
                return;
            }
            next(login.session.token(QDateTime::currentDateTimeUtc()), true, {});
        }))
        return;

    QUrl authUrl(m_baseUrl);
    authUrl.setPath(QStringLiteral("/api/collections/users/auth-with-password"));
    QJsonObject body;
    body.insert(QStringLiteral("identity"), m_email);
    body.insert(QStringLiteral("password"), m_password);
    m_router->post(
        authUrl, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this, &login](const ArtworkReply &auth) {
            if (auth.status != 200) {
                login.session.clear();
                login.error = auth.error.isEmpty() ? QStringLiteral("login failed") : auth.error;
                login.gate.settle(false);
                return;
            }
            settlePasswordGrant(login, m_email, auth.body);
        },
        AssetReplyRouter::Lifetime::Kept);
}

void CatalogRemote::withAuthAndScope(
    const QString &forTripId,
    std::function<void(const QString &bearer, const QString &scopeId,
                       bool ok, const QString &error)> next)
{
    const QPointer<CatalogRemote> self(this);
    withAuth([self, forTripId, next](const QString &bearer, bool ok, const QString &error) {
        if (!self || !ok) {
            if (next)
                next({}, {}, false, error);
            return;
        }
        if (!self->m_activeWriteScopeId.isEmpty()) {
            if (next)
                next(bearer, self->m_activeWriteScopeId, true, {});
            return;
        }
        if (!forTripId.isEmpty()) {
            const QString knownTripScope = self->m_tripScopeByTripId.value(forTripId).trimmed();
            if (!knownTripScope.isEmpty()) {
                if (next)
                    next(bearer, knownTripScope, true, {});
                return;
            }
        }
        const QString explicitScope = self->m_scopeFallback ? self->m_scopeFallback().trimmed() : QString();
        if (!explicitScope.isEmpty()) {
            if (next)
                next(bearer, explicitScope, true, {});
            return;
        }
        if (!self->m_cachedScopeId.isEmpty()) {
            if (next)
                next(bearer, self->m_cachedScopeId, true, {});
            return;
        }
        QUrl url = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("scopes"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
        url.setQuery(q);
        self->m_router->get(url, bearer, [self, bearer, forTripId, next](const ArtworkReply &reply) {
            if (!self)
                return;
            const QString personalHint = self->m_personalScopeHint
                ? self->m_personalScopeHint().trimmed()
                : QString();
            QString why;
            if (replyFailed(reply, &why)) {
                if (!personalHint.isEmpty()) {
                    if (next)
                        next(bearer, personalHint, true, {});
                    return;
                }
                if (next)
                    next({}, {}, false, why);
                return;
            }
            const QJsonArray items = QJsonDocument::fromJson(reply.body).object()
                                         .value(QStringLiteral("items")).toArray();

            QString activeTripScope;
            if (!forTripId.isEmpty())
                activeTripScope = self->m_tripScopeByTripId.value(forTripId).trimmed();
            else if (self->m_trips && !self->m_trips->lastTripId().isEmpty())
                activeTripScope = self->m_tripScopeByTripId.value(self->m_trips->lastTripId()).trimmed();

            QVariantList scopesOut;
            QString matchedTripScope;
            QString bestSharedScope;
            int bestSharedMembers = 1;
            QString personalScopeFound;
            QString firstScope;

            for (const QJsonValue &v : items) {
                const QJsonObject obj = v.toObject();
                const QString id = obj.value(QStringLiteral("id")).toString().trimmed();
                if (id.isEmpty())
                    continue;
                if (firstScope.isEmpty())
                    firstScope = id;

                const QJsonArray members = obj.value(QStringLiteral("members")).toArray();
                const QJsonArray editors = obj.value(QStringLiteral("editors")).toArray();
                const QJsonArray owners = obj.value(QStringLiteral("owners")).toArray();
                const int memberCount = static_cast<int>(members.size());
                const bool isShared = (memberCount > 1)
                    || (!personalHint.isEmpty() && id != personalHint && memberCount >= 1);
                const bool writable = !editors.isEmpty() || !owners.isEmpty() || memberCount == 0;

                QVariantMap entry;
                entry.insert(QStringLiteral("id"), id);
                entry.insert(QStringLiteral("label"), obj.value(QStringLiteral("label")).toString());
                entry.insert(QStringLiteral("memberCount"), memberCount);
                entry.insert(QStringLiteral("isShared"), memberCount > 1);
                scopesOut.append(entry);

                if (!activeTripScope.isEmpty() && id == activeTripScope && writable)
                    matchedTripScope = id;
                if (memberCount > bestSharedMembers && writable) {
                    bestSharedMembers = memberCount;
                    bestSharedScope = id;
                } else if (bestSharedScope.isEmpty() && isShared && memberCount > 1) {
                    bestSharedScope = id;
                }
                if (!personalHint.isEmpty() && id == personalHint)
                    personalScopeFound = id;
            }

            self->m_availableScopes = scopesOut;
            emit self->availableScopesChanged();

            QString picked = matchedTripScope;
            if (picked.isEmpty())
                picked = bestSharedScope;
            if (picked.isEmpty())
                picked = !personalScopeFound.isEmpty() ? personalScopeFound : personalHint;
            if (picked.isEmpty())
                picked = firstScope;

            if (picked.isEmpty()) {
                if (next)
                    next({}, {}, false, QStringLiteral("no accessible scope"));
                return;
            }
            self->m_cachedScopeId = picked;
            if (next)
                next(bearer, picked, true, {});
        });
    });
}

void CatalogRemote::pushOutstanding()
{
    pushOutstandingTrips();
    pushOutstandingSegments();
    pushOutstandingEvents();
    pushOutstandingExpenses();
}

void CatalogRemote::pushOutstandingTrips()
{
    if (m_applyingRemote || !m_trips)
        return;

    auto trackDelete = [this](const QString &key, auto start) {
        if (key.isEmpty() || m_syncInFlight.contains(key))
            return;
        m_syncInFlight.insert(key);
        start([this, key](bool, const QString &) { m_syncInFlight.remove(key); });
    };

    for (const QString &id : m_trips->syncMarks().tombstones()) {
        if (!isPbRecordId(id))
            continue;
        const QString rowId = id;
        trackDelete(inflightKey(QLatin1Char('t'), rowId),
                    [this, rowId](auto done) { deleteRemoteTrip(rowId, std::move(done)); });
    }
    for (const TripCatalogEntry &trip : m_trips->trips()) {
        if (!trip.fixtureKey.isEmpty() || !isPbRecordId(trip.id))
            continue;
        const CatalogSyncMarks marks = m_trips->syncMarks();
        if (!marks.dirty(trip.id))
            continue;
        const QString key = inflightKey(QLatin1Char('t'), trip.id);
        const int gen = marks.generation(trip.id);
        if (m_syncInFlight.contains(key) || isContestedHold(key, gen))
            continue;
        m_syncInFlight.insert(key);
        sendTrip(trip, marks.acked(trip.id), gen);
    }
}

void CatalogRemote::pushOutstandingSegments()
{
    if (m_applyingRemote || !m_segments)
        return;

    auto trackDelete = [this](const QString &key, auto start) {
        if (key.isEmpty() || m_syncInFlight.contains(key))
            return;
        m_syncInFlight.insert(key);
        start([this, key](bool, const QString &) { m_syncInFlight.remove(key); });
    };

    for (const QString &id : m_segments->syncMarks().tombstones()) {
        if (!isPbRecordId(id))
            continue;
        const QString rowId = id;
        trackDelete(inflightKey(QLatin1Char('s'), rowId),
                    [this, rowId](auto done) { deleteRemoteSegment(rowId, std::move(done)); });
    }
    for (const SegmentCatalogEntry &segment : m_segments->segments()) {
        if (!isPbRecordId(segment.id) || !isPbRecordId(segment.tripId))
            continue;
        const CatalogSyncMarks marks = m_segments->syncMarks();
        if (!marks.dirty(segment.id))
            continue;
        const QString key = inflightKey(QLatin1Char('s'), segment.id);
        const int gen = marks.generation(segment.id);
        if (m_syncInFlight.contains(key) || isContestedHold(key, gen))
            continue;
        m_syncInFlight.insert(key);
        sendSegment(segment, marks.acked(segment.id), gen);
    }
}

void CatalogRemote::pushOutstandingEvents()
{
    if (m_applyingRemote || !m_events)
        return;

    auto trackDelete = [this](const QString &key, auto start) {
        if (key.isEmpty() || m_syncInFlight.contains(key))
            return;
        m_syncInFlight.insert(key);
        start([this, key](bool, const QString &) { m_syncInFlight.remove(key); });
    };

    for (const QString &id : m_events->syncMarks().tombstones()) {
        if (!isPbRecordId(id))
            continue;
        const QString rowId = id;
        trackDelete(inflightKey(QLatin1Char('e'), rowId),
                    [this, rowId](auto done) { deleteRemoteOccasion(rowId, std::move(done)); });
    }
    for (const DayEventEntry &event : m_events->events()) {
        if (!isPbRecordId(event.id) || !isPbRecordId(event.tripId) || !event.date.isValid())
            continue;
        const CatalogSyncMarks marks = m_events->syncMarks();
        if (!marks.dirty(event.id))
            continue;
        const QString key = inflightKey(QLatin1Char('e'), event.id);
        const int gen = marks.generation(event.id);
        if (m_syncInFlight.contains(key) || isContestedHold(key, gen))
            continue;
        m_syncInFlight.insert(key);
        sendEvent(event, marks.acked(event.id), gen);
    }
}

void CatalogRemote::pushOutstandingExpenses()
{
    if (m_applyingRemote || !m_expenses)
        return;

    auto trackDelete = [this](const QString &key, auto start) {
        if (key.isEmpty() || m_syncInFlight.contains(key))
            return;
        m_syncInFlight.insert(key);
        start([this, key](bool, const QString &) { m_syncInFlight.remove(key); });
    };

    for (const QString &id : m_expenses->syncMarks().tombstones()) {
        if (!isPbRecordId(id))
            continue;
        const QString rowId = id;
        trackDelete(inflightKey(QLatin1Char('x'), rowId),
                    [this, rowId](auto done) { deleteRemoteExpense(rowId, std::move(done)); });
    }
    for (const ExpenseEntry &expense : m_expenses->expenses()) {
        if (!isPbRecordId(expense.id) || expense.amount <= 0.0 || expense.currency.trimmed().isEmpty())
            continue;
        const CatalogSyncMarks marks = m_expenses->syncMarks();
        if (!marks.dirty(expense.id))
            continue;
        const QString key = inflightKey(QLatin1Char('x'), expense.id);
        const int gen = marks.generation(expense.id);
        if (m_syncInFlight.contains(key) || isContestedHold(key, gen))
            continue;
        m_syncInFlight.insert(key);
        sendExpense(expense, marks.acked(expense.id), gen);
    }
}

void CatalogRemote::pushTrip(const TripCatalogEntry &trip,
                             std::function<void(bool ok, const QString &error)> done)
{
    const QString key = inflightKey(QLatin1Char('t'), trip.id);
    if (!m_syncInFlight.contains(key))
        m_syncInFlight.insert(key);
    const int generation = m_trips ? m_trips->syncMarks().generation(trip.id) : 0;
    sendTrip(trip, false, generation, std::move(done));
}

void CatalogRemote::sendTrip(const TripCatalogEntry &trip, bool update, int generation,
                             std::function<void(bool ok, const QString &error)> done)
{
    const QString key = inflightKey(QLatin1Char('t'), trip.id);
    const QString scopeAtSend = m_trips ? m_trips->scopeId() : QString();
    const QPointer<CatalogRemote> self(this);
    auto finish = [self, key, trip, update, generation, scopeAtSend, done](
                      bool ok, const QString &error, const ArtworkReply *reply) {
        if (!self)
            return;
        self->m_syncInFlight.remove(key);
        bool follow = false;
        if (self->m_trips && self->m_trips->scopeId() == scopeAtSend && reply
            && (ok || reply->status == 400)) {
            if (ok) {
                const QString updated = QJsonDocument::fromJson(reply->body).object()
                                            .value(QStringLiteral("updated")).toString();
                if (!updated.isEmpty())
                    self->m_lastSeenRemoteUpdated.insert(key, updated);
                self->m_contestedGeneration.remove(key);
            }
            follow = settleCatalogWrite(self->m_trips->syncMarks(), trip.id, generation, update, *reply);
        }
        if (done)
            done(ok, error);
        if (follow)
            self->pushOutstanding();
    };

    if (!trip.fixtureKey.isEmpty() || !isPbRecordId(trip.id)) {
        finish(false, QStringLiteral("non-syncable trip id"), nullptr);
        return;
    }
    if (update && m_trips
        && checkPatchConflict(QStringLiteral("trips"), key, trip.id, generation,
                              m_trips->syncMarks().updated(trip.id), trip.toJson())) {
        finish(false, QStringLiteral("concurrent edit conflict"), nullptr);
        return;
    }
    withAuthAndScope(trip.id, [self, trip, update, finish](const QString &bearer, const QString &scopeId,
                                                           bool ok, const QString &error) {
        if (!self || !ok) {
            finish(false, error, nullptr);
            return;
        }
        const QDate start = trip.start.isValid() ? trip.start : QDate::currentDate();
        const QDate end = (trip.end.isValid() && trip.end >= start) ? trip.end : start;
        QJsonObject body;
        if (!update)
            body.insert(QStringLiteral("id"), trip.id);
        body.insert(QStringLiteral("scope"), scopeId);
        body.insert(QStringLiteral("type"), trip.kind);
        body.insert(QStringLiteral("name"), trip.name);
        body.insert(QStringLiteral("start"), start.toString(Qt::ISODate));
        body.insert(QStringLiteral("end"), end.toString(Qt::ISODate));

        QUrl url = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("trips"));
        if (update)
            url.setPath(url.path() + QLatin1Char('/') + trip.id);
        const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
        auto onReply = [finish](const ArtworkReply &reply) {
            QString why;
            const bool accepted = !replyFailed(reply, &why);
            finish(accepted, accepted ? QString() : why, &reply);
        };
        if (update)
            self->m_router->patch(url, bearer, payload, onReply);
        else
            self->m_router->post(url, bearer, payload, onReply);
    });
}

void CatalogRemote::pushSegment(const SegmentCatalogEntry &segment,
                                std::function<void(bool ok, const QString &error)> done)
{
    const QString key = inflightKey(QLatin1Char('s'), segment.id);
    if (!m_syncInFlight.contains(key))
        m_syncInFlight.insert(key);
    const int generation = m_segments ? m_segments->syncMarks().generation(segment.id) : 0;
    sendSegment(segment, false, generation, std::move(done));
}

void CatalogRemote::sendSegment(const SegmentCatalogEntry &segment, bool update, int generation,
                                std::function<void(bool ok, const QString &error)> done)
{
    const QString key = inflightKey(QLatin1Char('s'), segment.id);
    const QString scopeAtSend = m_segments ? m_segments->scopeId() : QString();
    const QPointer<CatalogRemote> self(this);
    auto finish = [self, key, segment, update, generation, scopeAtSend, done](
                      bool ok, const QString &error, const ArtworkReply *reply) {
        if (!self)
            return;
        self->m_syncInFlight.remove(key);
        bool follow = false;
        if (self->m_segments && self->m_segments->scopeId() == scopeAtSend && reply
            && (ok || reply->status == 400)) {
            if (ok) {
                const QString updated = QJsonDocument::fromJson(reply->body).object()
                                            .value(QStringLiteral("updated")).toString();
                if (!updated.isEmpty())
                    self->m_lastSeenRemoteUpdated.insert(key, updated);
                self->m_contestedGeneration.remove(key);
            }
            follow = settleCatalogWrite(self->m_segments->syncMarks(), segment.id, generation, update,
                                        *reply);
        }
        if (done)
            done(ok, error);
        if (follow)
            self->pushOutstanding();
    };

    if (!isPbRecordId(segment.id) || !isPbRecordId(segment.tripId)) {
        finish(false, QStringLiteral("non-syncable segment id"), nullptr);
        return;
    }
    if (update && m_segments
        && checkPatchConflict(QStringLiteral("segments"), key, segment.id, generation,
                              m_segments->syncMarks().updated(segment.id), segment.toJson())) {
        finish(false, QStringLiteral("concurrent edit conflict"), nullptr);
        return;
    }
    withAuthAndScope(segment.tripId, [self, segment, update, finish](
                                         const QString &bearer, const QString &scopeId,
                                         bool ok, const QString &error) {
        if (!self || !ok) {
            finish(false, error, nullptr);
            return;
        }
        QJsonObject body;
        if (!update)
            body.insert(QStringLiteral("id"), segment.id);
        body.insert(QStringLiteral("scope"), scopeId);
        body.insert(QStringLiteral("trip"), segment.tripId);
        body.insert(QStringLiteral("kind"), segment.kind);
        if (!segment.operatorName.trimmed().isEmpty())
            body.insert(QStringLiteral("operator"), segment.operatorName.trimmed());
        if (segment.start.isValid())
            body.insert(QStringLiteral("start"), segment.start.toString(Qt::ISODate));
        if (segment.end.isValid())
            body.insert(QStringLiteral("end"), segment.end.toString(Qt::ISODate));

        QUrl url = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("segments"));
        if (update)
            url.setPath(url.path() + QLatin1Char('/') + segment.id);
        const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
        auto onReply = [finish](const ArtworkReply &reply) {
            QString why;
            const bool accepted = !replyFailed(reply, &why);
            finish(accepted, accepted ? QString() : why, &reply);
        };
        if (update)
            self->m_router->patch(url, bearer, payload, onReply);
        else
            self->m_router->post(url, bearer, payload, onReply);
    });
}

void CatalogRemote::ensureDayRecord(
    const QString &bearer, const QString &scopeId, const QString &tripId, const QDate &date,
    std::function<void(const QString &dayId, const QString &error)> next)
{
    const QString iso = date.toString(Qt::ISODate);
    QUrl listUrl = recordsUrl(QUrl(m_baseUrl), QStringLiteral("days"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("filter"),
                   QStringLiteral("(trip=") + ArtworkEnsure::quoteFilter(tripId)
                       + QStringLiteral(" && date~") + ArtworkEnsure::quoteFilter(iso)
                       + QStringLiteral(")"));
    q.addQueryItem(QStringLiteral("perPage"), QStringLiteral("1"));
    listUrl.setQuery(q);

    const QPointer<CatalogRemote> self(this);
    m_router->get(listUrl, bearer, [self, bearer, scopeId, tripId, iso, next](const ArtworkReply &reply) {
        if (!self)
            return;
        QString why;
        if (!replyFailed(reply, &why)) {
            const QJsonArray items = QJsonDocument::fromJson(reply.body).object()
                                         .value(QStringLiteral("items")).toArray();
            if (!items.isEmpty()) {
                const QString existingId = items.first().toObject().value(QStringLiteral("id")).toString();
                if (!existingId.isEmpty()) {
                    if (next)
                        next(existingId, {});
                    return;
                }
            }
        }
        QJsonObject dayBody;
        dayBody.insert(QStringLiteral("scope"), scopeId);
        dayBody.insert(QStringLiteral("trip"), tripId);
        dayBody.insert(QStringLiteral("date"), iso);
        dayBody.insert(QStringLiteral("kind"), QStringLiteral("rest"));
        dayBody.insert(QStringLiteral("segment_time_offset_min"), 0);
        const QUrl createUrl = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("days"));
        self->m_router->post(
            createUrl, bearer, QJsonDocument(dayBody).toJson(QJsonDocument::Compact),
            [next](const ArtworkReply &created) {
                QString createWhy;
                if (replyFailed(created, &createWhy)) {
                    if (next)
                        next({}, createWhy);
                    return;
                }
                const QString newId = QJsonDocument::fromJson(created.body).object()
                                          .value(QStringLiteral("id")).toString();
                if (next)
                    next(newId, newId.isEmpty() ? QStringLiteral("missing day id") : QString());
            });
    });
}

void CatalogRemote::pushDayEvent(const DayEventEntry &event,
                                 std::function<void(bool ok, const QString &error)> done)
{
    const QString key = inflightKey(QLatin1Char('e'), event.id);
    if (!m_syncInFlight.contains(key))
        m_syncInFlight.insert(key);
    const int generation = m_events ? m_events->syncMarks().generation(event.id) : 0;
    sendEvent(event, false, generation, std::move(done));
}

void CatalogRemote::sendEvent(const DayEventEntry &event, bool update, int generation,
                              std::function<void(bool ok, const QString &error)> done)
{
    const QString key = inflightKey(QLatin1Char('e'), event.id);
    const QString scopeAtSend = m_events ? m_events->scopeId() : QString();
    const QPointer<CatalogRemote> self(this);
    auto finish = [self, key, event, update, generation, scopeAtSend, done](
                      bool ok, const QString &error, const ArtworkReply *reply) {
        if (!self)
            return;
        self->m_syncInFlight.remove(key);
        bool follow = false;
        if (self->m_events && self->m_events->scopeId() == scopeAtSend && reply
            && (ok || reply->status == 400)) {
            if (ok) {
                const QString updated = QJsonDocument::fromJson(reply->body).object()
                                            .value(QStringLiteral("updated")).toString();
                if (!updated.isEmpty())
                    self->m_lastSeenRemoteUpdated.insert(key, updated);
                self->m_contestedGeneration.remove(key);
            }
            follow = settleCatalogWrite(self->m_events->syncMarks(), event.id, generation, update,
                                        *reply);
        }
        if (done)
            done(ok, error);
        if (follow)
            self->pushOutstanding();
    };

    if (!isPbRecordId(event.id) || !isPbRecordId(event.tripId) || !event.date.isValid()) {
        finish(false, QStringLiteral("non-syncable day event"), nullptr);
        return;
    }
    if (update && m_events
        && checkPatchConflict(QStringLiteral("occasions"), key, event.id, generation,
                              m_events->syncMarks().updated(event.id), occasionComparable(event))) {
        finish(false, QStringLiteral("concurrent edit conflict"), nullptr);
        return;
    }
    withAuthAndScope(event.tripId, [self, event, update, finish](
                                       const QString &bearer, const QString &scopeId,
                                       bool ok, const QString &error) {
        if (!self || !ok) {
            finish(false, error, nullptr);
            return;
        }
        self->ensureDayRecord(
            bearer, scopeId, event.tripId, event.date,
            [self, bearer, scopeId, event, update, finish](const QString &dayId, const QString &dayErr) {
                if (!self || dayId.isEmpty()) {
                    finish(false, dayErr, nullptr);
                    return;
                }
                QJsonObject occ;
                if (!update)
                    occ.insert(QStringLiteral("id"), event.id);
                occ.insert(QStringLiteral("scope"), scopeId);
                occ.insert(QStringLiteral("day"), dayId);
                occ.insert(QStringLiteral("kind"),
                           event.kind.trimmed().isEmpty() ? QStringLiteral("other") : event.kind);
                occ.insert(QStringLiteral("start"), event.start);
                occ.insert(QStringLiteral("label"), event.name);
                occ.insert(QStringLiteral("note"), event.note);
                occ.insert(QStringLiteral("detail"), event.detail.isEmpty() ? event.note : event.detail);

                QUrl url = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("occasions"));
                if (update)
                    url.setPath(url.path() + QLatin1Char('/') + event.id);
                const QByteArray payload = QJsonDocument(occ).toJson(QJsonDocument::Compact);
                auto onReply = [finish](const ArtworkReply &reply) {
                    QString why;
                    const bool accepted = !replyFailed(reply, &why);
                    finish(accepted, accepted ? QString() : why, &reply);
                };
                if (update)
                    self->m_router->patch(url, bearer, payload, onReply);
                else
                    self->m_router->post(url, bearer, payload, onReply);
            });
    });
}

template <typename Store>
void finishCatalogDelete(Store *store, const QString &id, const ArtworkReply &reply,
                         const std::function<void(bool, const QString &)> &done)
{
    if (reply.status == 404) {
        if (store)
            store->syncMarks().dropTombstone(id);
        if (done)
            done(true, {});
        return;
    }
    QString why;
    if (replyFailed(reply, &why)) {
        if (done)
            done(false, why);
        return;
    }
    if (done)
        done(true, {});
}

void CatalogRemote::deleteRemoteTrip(const QString &tripId,
                                     std::function<void(bool ok, const QString &error)> done)
{
    if (!isPbRecordId(tripId)) {
        if (done)
            done(false, QStringLiteral("non-syncable trip id"));
        return;
    }
    const QPointer<CatalogRemote> self(this);
    withAuth([self, tripId, done](const QString &bearer, bool ok, const QString &error) {
        if (!self || !ok) {
            if (done)
                done(false, error);
            return;
        }
        QUrl url = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("trips"));
        url.setPath(url.path() + QLatin1Char('/') + tripId);
        self->m_router->destroy(url, bearer, [self, tripId, done](const ArtworkReply &reply) {
            finishCatalogDelete(self ? self->m_trips : nullptr, tripId, reply, done);
        });
    });
}

void CatalogRemote::deleteRemoteSegment(const QString &segmentId,
                                        std::function<void(bool ok, const QString &error)> done)
{
    if (!isPbRecordId(segmentId)) {
        if (done)
            done(false, QStringLiteral("non-syncable segment id"));
        return;
    }
    const QPointer<CatalogRemote> self(this);
    withAuth([self, segmentId, done](const QString &bearer, bool ok, const QString &error) {
        if (!self || !ok) {
            if (done)
                done(false, error);
            return;
        }
        QUrl url = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("segments"));
        url.setPath(url.path() + QLatin1Char('/') + segmentId);
        self->m_router->destroy(url, bearer, [self, segmentId, done](const ArtworkReply &reply) {
            finishCatalogDelete(self ? self->m_segments : nullptr, segmentId, reply, done);
        });
    });
}

void CatalogRemote::deleteRemoteOccasion(const QString &occasionId,
                                         std::function<void(bool ok, const QString &error)> done)
{
    if (!isPbRecordId(occasionId)) {
        if (done)
            done(false, QStringLiteral("non-syncable occasion id"));
        return;
    }
    const QPointer<CatalogRemote> self(this);
    withAuth([self, occasionId, done](const QString &bearer, bool ok, const QString &error) {
        if (!self || !ok) {
            if (done)
                done(false, error);
            return;
        }
        QUrl url = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("occasions"));
        url.setPath(url.path() + QLatin1Char('/') + occasionId);
        self->m_router->destroy(url, bearer, [self, occasionId, done](const ArtworkReply &reply) {
            finishCatalogDelete(self ? self->m_events : nullptr, occasionId, reply, done);
        });
    });
}

void CatalogRemote::pushExpense(const ExpenseEntry &expense,
                                std::function<void(bool ok, const QString &error)> done)
{
    const QString key = inflightKey(QLatin1Char('x'), expense.id);
    if (!m_syncInFlight.contains(key))
        m_syncInFlight.insert(key);
    const int generation = m_expenses ? m_expenses->syncMarks().generation(expense.id) : 0;
    sendExpense(expense, false, generation, std::move(done));
}

void CatalogRemote::sendExpense(const ExpenseEntry &expense, bool update, int generation,
                                std::function<void(bool ok, const QString &error)> done)
{
    const QString key = inflightKey(QLatin1Char('x'), expense.id);
    const QString scopeAtSend = m_expenses ? m_expenses->scopeId() : QString();
    const QPointer<CatalogRemote> self(this);
    auto finish = [self, key, expense, update, generation, scopeAtSend, done](
                      bool ok, const QString &error, const ArtworkReply *reply) {
        if (!self)
            return;
        self->m_syncInFlight.remove(key);
        bool follow = false;
        if (self->m_expenses && self->m_expenses->scopeId() == scopeAtSend && reply
            && (ok || reply->status == 400)) {
            if (ok) {
                const QString updated = QJsonDocument::fromJson(reply->body).object()
                                            .value(QStringLiteral("updated")).toString();
                if (!updated.isEmpty())
                    self->m_lastSeenRemoteUpdated.insert(key, updated);
                self->m_contestedGeneration.remove(key);
            }
            follow = settleCatalogWrite(self->m_expenses->syncMarks(), expense.id, generation, update,
                                        *reply);
        }
        if (done)
            done(ok, error);
        if (follow)
            self->pushOutstanding();
    };

    if (!isPbRecordId(expense.id) || expense.amount <= 0.0 || expense.currency.trimmed().isEmpty()) {
        finish(false, QStringLiteral("non-syncable expense"), nullptr);
        return;
    }
    if (update && m_expenses
        && checkPatchConflict(QStringLiteral("expenses"), key, expense.id, generation,
                              m_expenses->syncMarks().updated(expense.id), expenseComparable(expense))) {
        finish(false, QStringLiteral("concurrent edit conflict"), nullptr);
        return;
    }
    withAuthAndScope(expense.tripId, [self, expense, update, finish](
                                         const QString &bearer, const QString &scopeId,
                                         bool ok, const QString &error) {
        if (!self || !ok) {
            finish(false, error, nullptr);
            return;
        }
        auto postExpense = [self, bearer, scopeId, expense, update, finish](const QString &dayId) {
            if (!self)
                return;
            QJsonObject body;
            if (!update)
                body.insert(QStringLiteral("id"), expense.id);
            body.insert(QStringLiteral("scope"), scopeId);
            if (isPbRecordId(expense.tripId))
                body.insert(QStringLiteral("trip"), expense.tripId);
            if (!dayId.isEmpty())
                body.insert(QStringLiteral("day"), dayId);
            body.insert(QStringLiteral("amount"), expense.amount);
            body.insert(QStringLiteral("currency"), expense.currency.trimmed().toUpper());
            if (!expense.note.trimmed().isEmpty())
                body.insert(QStringLiteral("note"), expense.note.trimmed());
            if (!expense.splitRule.trimmed().isEmpty())
                body.insert(QStringLiteral("split_rule"), expense.splitRule.trimmed());

            QUrl url = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("expenses"));
            if (update)
                url.setPath(url.path() + QLatin1Char('/') + expense.id);
            const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
            auto onReply = [finish](const ArtworkReply &reply) {
                QString why;
                const bool accepted = !replyFailed(reply, &why);
                finish(accepted, accepted ? QString() : why, &reply);
            };
            if (update)
                self->m_router->patch(url, bearer, payload, onReply);
            else
                self->m_router->post(url, bearer, payload, onReply);
        };

        if (isPbRecordId(expense.tripId) && expense.date.isValid()) {
            self->ensureDayRecord(
                bearer, scopeId, expense.tripId, expense.date,
                [postExpense](const QString &dayId, const QString &) {
                    postExpense(dayId);
                });
            return;
        }
        postExpense({});
    });
}

void CatalogRemote::deleteRemoteExpense(const QString &expenseId,
                                        std::function<void(bool ok, const QString &error)> done)
{
    if (!isPbRecordId(expenseId)) {
        if (done)
            done(false, QStringLiteral("non-syncable expense id"));
        return;
    }
    const QPointer<CatalogRemote> self(this);
    withAuth([self, expenseId, done](const QString &bearer, bool ok, const QString &error) {
        if (!self || !ok) {
            if (done)
                done(false, error);
            return;
        }
        QUrl url = recordsUrl(QUrl(self->m_baseUrl), QStringLiteral("expenses"));
        url.setPath(url.path() + QLatin1Char('/') + expenseId);
        self->m_router->destroy(url, bearer, [self, expenseId, done](const ArtworkReply &reply) {
            finishCatalogDelete(self ? self->m_expenses : nullptr, expenseId, reply, done);
        });
    });
}

namespace {

constexpr int kCatalogListPageCap = 50;

class CatalogListWalk : public QObject
{
public:
    CatalogListWalk(AssetReplyRouter *router, QUrl url, QUrlQuery query, QString bearer,
                    std::function<void(bool, const QJsonArray &, const QString &)> done,
                    QObject *parent)
        : QObject(parent)
        , m_router(router)
        , m_url(std::move(url))
        , m_query(std::move(query))
        , m_bearer(std::move(bearer))
        , m_done(std::move(done))
    {
    }

    void start() { fetch(1); }

private:
    void finish(bool ok, const QString &error)
    {
        const QJsonArray items = ok ? m_items : QJsonArray();
        auto done = std::move(m_done);
        deleteLater();
        if (done)
            done(ok, items, error);
    }

    void fetch(int page)
    {
        if (page > kCatalogListPageCap) {
            finish(false, QStringLiteral("catalog page cap"));
            return;
        }
        QUrlQuery query = m_query;
        query.addQueryItem(QStringLiteral("page"), QString::number(page));
        QUrl url = m_url;
        url.setQuery(query);
        const QPointer<CatalogListWalk> self(this);
        m_router->get(url, m_bearer, [self, page](const ArtworkReply &reply) {
            if (!self)
                return;
            QString why;
            if (listPageFailed(reply, &why)) {
                self->finish(false, why);
                return;
            }
            const QJsonObject body = QJsonDocument::fromJson(reply.body).object();
            const QJsonArray rows = body.value(QStringLiteral("items")).toArray();
            for (const QJsonValue &row : rows)
                self->m_items.append(row);
            const int totalPages = body.value(QStringLiteral("totalPages")).toInt(1);
            if (page >= totalPages)
                self->finish(true, {});
            else
                self->fetch(page + 1);
        });
    }

    AssetReplyRouter *m_router;
    QUrl m_url;
    QUrlQuery m_query;
    QString m_bearer;
    QJsonArray m_items;
    std::function<void(bool, const QJsonArray &, const QString &)> m_done;
};

void fetchCatalogList(QObject *parent, AssetReplyRouter *router, const QUrl &url,
                      const QUrlQuery &query, const QString &bearer,
                      std::function<void(bool, const QJsonArray &, const QString &)> done)
{
    auto *walk = new CatalogListWalk(router, url, query, bearer, std::move(done), parent);
    walk->start();
}

void applyCurrencyReferenceFacts(const QByteArray &body)
{
    const QJsonObject rootObj = QJsonDocument::fromJson(body).object();
    QJsonArray rows = rootObj.value(QStringLiteral("facts")).toArray();
    if (rows.isEmpty())
        rows = rootObj.value(QStringLiteral("items")).toArray();
    for (const QJsonValue &itemVal : rows) {
        const QJsonValue val = itemVal.toObject().value(QStringLiteral("value"));
        if (val.isObject()) {
            CurrencyConverterService::instance()->applyLiveQuotes(val.toObject());
            return;
        }
    }
    const QJsonValue directVal = rootObj.value(QStringLiteral("value"));
    if (directVal.isObject())
        CurrencyConverterService::instance()->applyLiveQuotes(directVal.toObject());
}

} // namespace

void CatalogRemote::refresh(std::function<void(bool ok, const QString &error)> done)
{
    const QPointer<CatalogRemote> self(this);
    withAuth([self, done](const QString &bearer, bool ok, const QString &error) {
        if (!self || !ok) {
            if (done)
                done(false, error);
            return;
        }

        QSet<QString> prePullTrips;
        if (self->m_trips) {
            for (const TripCatalogEntry &t : self->m_trips->trips()) {
                if (!t.fixtureKey.isEmpty() || t.id.isEmpty())
                    continue;
                const CatalogSyncMarks marks = self->m_trips->syncMarks();
                if (marks.acked(t.id) && !marks.dirty(t.id)
                    && !marks.tombstoned(t.id) && !marks.legacy(t.id)) {
                    prePullTrips.insert(t.id);
                }
            }
        }
        const QSet<QString> prePullSegs = self->m_segments
            ? snapshotCleanAckedIds(self->m_segments->segments(), self->m_segments->syncMarks())
            : QSet<QString>{};
        const QSet<QString> prePullOccs = self->m_events
            ? snapshotCleanAckedIds(self->m_events->events(), self->m_events->syncMarks())
            : QSet<QString>{};
        const QSet<QString> prePullExps = self->m_expenses
            ? snapshotCleanAckedIds(self->m_expenses->expenses(), self->m_expenses->syncMarks())
            : QSet<QString>{};

        QUrlQuery listQuery;
        listQuery.addQueryItem(QStringLiteral("perPage"), QStringLiteral("200"));
        const QUrl base(self->m_baseUrl);
        fetchCatalogList(
            self, self->m_router.get(), recordsUrl(base, QStringLiteral("trips")), listQuery, bearer,
            [self, bearer, listQuery, base, prePullTrips, prePullSegs, prePullOccs, prePullExps, done](
                bool tripsOk, const QJsonArray &remoteTrips, const QString &why) {
                if (!self)
                    return;
                if (!tripsOk) {
                    if (done)
                        done(false, why);
                    return;
                }

                fetchCatalogList(
                    self, self->m_router.get(), recordsUrl(base, QStringLiteral("segments")), listQuery, bearer,
                    [self, bearer, listQuery, base, remoteTrips, prePullTrips, prePullSegs, prePullOccs, prePullExps, done](
                        bool segsOk, const QJsonArray &remoteSegs, const QString &) {
                        if (!self)
                            return;
                        QUrlQuery occQuery = listQuery;
                        occQuery.addQueryItem(QStringLiteral("expand"), QStringLiteral("day"));
                        fetchCatalogList(
                            self, self->m_router.get(), recordsUrl(base, QStringLiteral("occasions")), occQuery, bearer,
                            [self, bearer, base, occQuery, remoteTrips, remoteSegs, segsOk,
                             prePullTrips, prePullSegs, prePullOccs, prePullExps, done](
                                bool occsOk, const QJsonArray &remoteOccs, const QString &) {
                                if (!self)
                                    return;

                                auto finishApply = [self, bearer, remoteTrips, remoteSegs, segsOk,
                                                    remoteOccs, occsOk, prePullTrips, prePullSegs,
                                                    prePullOccs, prePullExps, done](
                                                       const QJsonArray &remoteExps, bool expsOk) {
                                    if (!self)
                                        return;
                                    self->m_applyingRemote = true;
                                    if (self->m_trips) {
                                        QSet<QString> seen;
                                        for (const QJsonValue &v : remoteTrips) {
                                            const QJsonObject obj = v.toObject();
                                            const QString remoteUpdated = obj.value(QStringLiteral("updated")).toString();
                                            const QString remoteScope = obj.value(QStringLiteral("scope")).toString().trimmed();
                                            TripCatalogEntry t;
                                            t.id = obj.value(QStringLiteral("id")).toString();
                                            if (!t.id.isEmpty()) {
                                                seen.insert(t.id);
                                                if (!remoteScope.isEmpty())
                                                    self->m_tripScopeByTripId.insert(t.id, remoteScope);
                                            }
                                            t.name = obj.value(QStringLiteral("name")).toString();
                                            t.kind = obj.value(QStringLiteral("type")).toString();
                                            t.start = parsePbIsoDate(obj.value(QStringLiteral("start")).toString());
                                            t.end = parsePbIsoDate(obj.value(QStringLiteral("end")).toString());
                                            if (t.id.isEmpty() || t.name.isEmpty())
                                                continue;
                                            const QString key = inflightKey(QLatin1Char('t'), t.id);
                                            if (!remoteUpdated.isEmpty()
                                                && remoteUpdated >= self->m_lastSeenRemoteUpdated.value(key)) {
                                                self->m_lastSeenRemoteUpdated.insert(key, remoteUpdated);
                                                self->m_lastSeenRemoteComparable.insert(key, t.toJson());
                                                self->m_lastSeenRemoteRaw.insert(key, obj);
                                            }

                                            const TripCatalogEntry local = self->m_trips->find(t.id);
                                            const bool exists = !local.id.isEmpty();
                                            const CatalogSyncMarks marks = self->m_trips->syncMarks();
                                            const bool same = exists && local.toJson() == t.toJson();
                                            if (holdLegacyRow(marks, t.id, exists, same, remoteUpdated))
                                                continue;
                                            const QString baseUpd = marks.updated(t.id);
                                            if (exists && (marks.dirty(t.id) || marks.awaitingEcho(t.id)) && !same
                                                && !baseUpd.isEmpty() && !remoteUpdated.isEmpty()
                                                && remoteUpdated > baseUpd) {
                                                self->notePullConflict(QStringLiteral("trips"), key, t.id,
                                                                       marks.generation(t.id), remoteUpdated,
                                                                       local.toJson(), t.toJson(), obj);
                                                continue;
                                            }
                                            if (!catalogRemoteWins(exists, same, marks.dirty(t.id),
                                                                   marks.tombstoned(t.id), marks.awaitingEcho(t.id),
                                                                   baseUpd, remoteUpdated))
                                                continue;
                                            self->m_trips->saveTrip(t, CatalogWriteOrigin::Remote, remoteUpdated);
                                        }
                                        QStringList localIds;
                                        QStringList toDeleteLocally;
                                        for (const TripCatalogEntry &have : self->m_trips->trips()) {
                                            localIds.append(have.id);
                                            if (have.fixtureKey.isEmpty() && !seen.contains(have.id)) {
                                                const CatalogSyncMarks marks = self->m_trips->syncMarks();
                                                if (!marks.tombstoned(have.id)) {
                                                    if (marks.acked(have.id) && marks.dirty(have.id)
                                                        && isPbRecordId(have.id)) {
                                                        self->noteDeletionConflict(
                                                            QStringLiteral("trips"),
                                                            inflightKey(QLatin1Char('t'), have.id),
                                                            have.id, marks.generation(have.id));
                                                    } else if (prePullTrips.contains(have.id)
                                                               && marks.acked(have.id)
                                                               && !marks.dirty(have.id)) {
                                                        toDeleteLocally.append(have.id);
                                                    }
                                                }
                                            }
                                        }
                                        for (const QString &goneId : toDeleteLocally) {
                                            self->m_trips->removeTrip(goneId);
                                            self->m_trips->syncMarks().dropTombstone(goneId);
                                        }
                                        finishLegacyPull(self->m_trips->syncMarks(), localIds, seen);
                                        self->m_trips->syncMarks().forgetMissingTombstones(seen);
                                    }
                                    if (self->m_segments && segsOk) {
                                        QSet<QString> seen;
                                        for (const QJsonValue &v : remoteSegs) {
                                            const QJsonObject obj = v.toObject();
                                            const QString remoteUpdated = obj.value(QStringLiteral("updated")).toString();
                                            SegmentCatalogEntry s;
                                            s.id = obj.value(QStringLiteral("id")).toString();
                                            if (!s.id.isEmpty())
                                                seen.insert(s.id);
                                            s.tripId = obj.value(QStringLiteral("trip")).toString();
                                            s.kind = obj.value(QStringLiteral("kind")).toString();
                                            s.operatorName = obj.value(QStringLiteral("operator")).toString();
                                            if (s.operatorName.isEmpty())
                                                s.operatorName = obj.value(QStringLiteral("vehicle_name")).toString();
                                            s.start = parsePbIsoDate(obj.value(QStringLiteral("start")).toString());
                                            s.end = parsePbIsoDate(obj.value(QStringLiteral("end")).toString());
                                            if (s.id.isEmpty() || s.tripId.isEmpty() || s.kind.isEmpty())
                                                continue;
                                            const QString key = inflightKey(QLatin1Char('s'), s.id);
                                            if (!remoteUpdated.isEmpty()
                                                && remoteUpdated >= self->m_lastSeenRemoteUpdated.value(key)) {
                                                self->m_lastSeenRemoteUpdated.insert(key, remoteUpdated);
                                                self->m_lastSeenRemoteComparable.insert(key, s.toJson());
                                                self->m_lastSeenRemoteRaw.insert(key, obj);
                                            }

                                            SegmentCatalogEntry local;
                                            for (const SegmentCatalogEntry &have : self->m_segments->segments()) {
                                                if (have.id == s.id) {
                                                    local = have;
                                                    break;
                                                }
                                            }
                                            const bool exists = !local.id.isEmpty();
                                            const CatalogSyncMarks marks = self->m_segments->syncMarks();
                                            const bool same = exists && local.toJson() == s.toJson();
                                            if (holdLegacyRow(marks, s.id, exists, same, remoteUpdated))
                                                continue;
                                            const QString baseUpd = marks.updated(s.id);
                                            if (exists && (marks.dirty(s.id) || marks.awaitingEcho(s.id)) && !same
                                                && !baseUpd.isEmpty() && !remoteUpdated.isEmpty()
                                                && remoteUpdated > baseUpd) {
                                                self->notePullConflict(QStringLiteral("segments"), key, s.id,
                                                                       marks.generation(s.id), remoteUpdated,
                                                                       local.toJson(), s.toJson(), obj);
                                                continue;
                                            }
                                            if (!catalogRemoteWins(exists, same, marks.dirty(s.id),
                                                                   marks.tombstoned(s.id), marks.awaitingEcho(s.id),
                                                                   baseUpd, remoteUpdated))
                                                continue;
                                            self->m_segments->saveSegment(s, CatalogWriteOrigin::Remote, remoteUpdated);
                                        }
                                        QStringList localIds;
                                        QStringList toDeleteLocally;
                                        for (const SegmentCatalogEntry &have : self->m_segments->segments()) {
                                            localIds.append(have.id);
                                            if (!seen.contains(have.id)) {
                                                const CatalogSyncMarks marks = self->m_segments->syncMarks();
                                                if (!marks.tombstoned(have.id)) {
                                                    if (isPbRecordId(have.id) && isPbRecordId(have.tripId)
                                                        && marks.acked(have.id) && marks.dirty(have.id)) {
                                                        self->noteDeletionConflict(
                                                            QStringLiteral("segments"),
                                                            inflightKey(QLatin1Char('s'), have.id),
                                                            have.id, marks.generation(have.id));
                                                    } else if (prePullSegs.contains(have.id)
                                                               && marks.acked(have.id)
                                                               && !marks.dirty(have.id)) {
                                                        toDeleteLocally.append(have.id);
                                                    }
                                                }
                                            }
                                        }
                                        for (const QString &goneId : toDeleteLocally) {
                                            self->m_segments->removeSegment(goneId);
                                            self->m_segments->syncMarks().dropTombstone(goneId);
                                        }
                                        finishLegacyPull(self->m_segments->syncMarks(), localIds, seen);
                                        self->m_segments->syncMarks().forgetMissingTombstones(seen);
                                    }
                                    if (self->m_events && occsOk) {
                                        QSet<QString> seen;
                                        for (const QJsonValue &v : remoteOccs) {
                                            const QJsonObject obj = v.toObject();
                                            const QString remoteUpdated = obj.value(QStringLiteral("updated")).toString();
                                            const QString id = obj.value(QStringLiteral("id")).toString();
                                            if (!id.isEmpty())
                                                seen.insert(id);
                                            const QJsonObject dayObj = obj.value(QStringLiteral("expand")).toObject()
                                                                           .value(QStringLiteral("day")).toObject();
                                            const QString tripId = dayObj.value(QStringLiteral("trip")).toString();
                                            const QDate date = parsePbIsoDate(dayObj.value(QStringLiteral("date")).toString());
                                            const QString label = obj.value(QStringLiteral("label")).toString();
                                            if (id.isEmpty() || tripId.isEmpty() || !date.isValid() || label.trimmed().isEmpty())
                                                continue;
                                            DayEventEntry ev;
                                            ev.id = id;
                                            ev.tripId = tripId;
                                            ev.date = date;
                                            ev.start = obj.value(QStringLiteral("start")).toString();
                                            ev.name = label;
                                            ev.note = obj.value(QStringLiteral("note")).toString();
                                            ev.detail = obj.value(QStringLiteral("detail")).toString();
                                            ev.kind = obj.value(QStringLiteral("kind")).toString(QStringLiteral("other"));
                                            ev.scope = QStringLiteral("Trip");

                                            const QString key = inflightKey(QLatin1Char('e'), ev.id);
                                            const QJsonObject remoteComp = occasionComparable(ev);
                                            if (!remoteUpdated.isEmpty()
                                                && remoteUpdated >= self->m_lastSeenRemoteUpdated.value(key)) {
                                                self->m_lastSeenRemoteUpdated.insert(key, remoteUpdated);
                                                self->m_lastSeenRemoteComparable.insert(key, remoteComp);
                                                self->m_lastSeenRemoteRaw.insert(key, obj);
                                            }

                                            DayEventEntry local;
                                            for (const DayEventEntry &have : self->m_events->events()) {
                                                if (have.id == ev.id) {
                                                    local = have;
                                                    break;
                                                }
                                            }
                                            const bool exists = !local.id.isEmpty();
                                            const CatalogSyncMarks marks = self->m_events->syncMarks();
                                            const bool same = exists && local.toJson() == ev.toJson();
                                            if (holdLegacyRow(marks, ev.id, exists, same, remoteUpdated))
                                                continue;
                                            const QString baseUpd = marks.updated(ev.id);
                                            if (exists && (marks.dirty(ev.id) || marks.awaitingEcho(ev.id)) && !same
                                                && !baseUpd.isEmpty() && !remoteUpdated.isEmpty()
                                                && remoteUpdated > baseUpd) {
                                                self->notePullConflict(QStringLiteral("occasions"), key, ev.id,
                                                                       marks.generation(ev.id), remoteUpdated,
                                                                       occasionComparable(local), remoteComp, obj);
                                                continue;
                                            }
                                            if (!catalogRemoteWins(exists, same, marks.dirty(ev.id),
                                                                   marks.tombstoned(ev.id), marks.awaitingEcho(ev.id),
                                                                   baseUpd, remoteUpdated))
                                                continue;
                                            self->m_events->saveEvent(ev, CatalogWriteOrigin::Remote, remoteUpdated);
                                        }
                                        QStringList localIds;
                                        QStringList toDeleteLocally;
                                        for (const DayEventEntry &have : self->m_events->events()) {
                                            localIds.append(have.id);
                                            if (!seen.contains(have.id)) {
                                                const CatalogSyncMarks marks = self->m_events->syncMarks();
                                                if (!marks.tombstoned(have.id)) {
                                                    if (isPbRecordId(have.id) && isPbRecordId(have.tripId)
                                                        && have.date.isValid()
                                                        && marks.acked(have.id) && marks.dirty(have.id)) {
                                                        self->noteDeletionConflict(
                                                            QStringLiteral("occasions"),
                                                            inflightKey(QLatin1Char('e'), have.id),
                                                            have.id, marks.generation(have.id));
                                                    } else if (prePullOccs.contains(have.id)
                                                               && marks.acked(have.id)
                                                               && !marks.dirty(have.id)) {
                                                        toDeleteLocally.append(have.id);
                                                    }
                                                }
                                            }
                                        }
                                        for (const QString &goneId : toDeleteLocally) {
                                            self->m_events->removeEvent(goneId);
                                            self->m_events->syncMarks().dropTombstone(goneId);
                                        }
                                        finishLegacyPull(self->m_events->syncMarks(), localIds, seen);
                                        self->m_events->syncMarks().forgetMissingTombstones(seen);
                                    }
                                    if (self->m_expenses && expsOk) {
                                        QSet<QString> seen;
                                        for (const QJsonValue &v : remoteExps) {
                                            const QJsonObject obj = v.toObject();
                                            const QString remoteUpdated = obj.value(QStringLiteral("updated")).toString();
                                            ExpenseEntry ex;
                                            ex.id = obj.value(QStringLiteral("id")).toString();
                                            if (!ex.id.isEmpty())
                                                seen.insert(ex.id);
                                            ex.tripId = obj.value(QStringLiteral("trip")).toString();
                                            const QJsonObject dayObj = obj.value(QStringLiteral("expand")).toObject()
                                                                           .value(QStringLiteral("day")).toObject();
                                            if (ex.tripId.isEmpty())
                                                ex.tripId = dayObj.value(QStringLiteral("trip")).toString();
                                            ex.date = parsePbIsoDate(dayObj.value(QStringLiteral("date")).toString());
                                            if (!ex.date.isValid())
                                                ex.date = parsePbIsoDate(obj.value(QStringLiteral("created")).toString());
                                            ex.amount = obj.value(QStringLiteral("amount")).toDouble();
                                            ex.currency = obj.value(QStringLiteral("currency")).toString().trimmed().toUpper();
                                            ex.note = obj.value(QStringLiteral("note")).toString();
                                            ex.splitRule = obj.value(QStringLiteral("split_rule")).toString();
                                            if (ex.id.isEmpty() || ex.amount <= 0.0 || ex.currency.isEmpty())
                                                continue;

                                            const QString key = inflightKey(QLatin1Char('x'), ex.id);
                                            const QJsonObject remoteComp = expenseComparable(ex);
                                            if (!remoteUpdated.isEmpty()
                                                && remoteUpdated >= self->m_lastSeenRemoteUpdated.value(key)) {
                                                self->m_lastSeenRemoteUpdated.insert(key, remoteUpdated);
                                                self->m_lastSeenRemoteComparable.insert(key, remoteComp);
                                                self->m_lastSeenRemoteRaw.insert(key, obj);
                                            }

                                            ExpenseEntry local;
                                            for (const ExpenseEntry &have : self->m_expenses->expenses()) {
                                                if (have.id == ex.id) {
                                                    local = have;
                                                    break;
                                                }
                                            }
                                            const bool exists = !local.id.isEmpty();
                                            const CatalogSyncMarks marks = self->m_expenses->syncMarks();
                                            const bool same = exists && local.toJson() == ex.toJson();
                                            if (holdLegacyRow(marks, ex.id, exists, same, remoteUpdated))
                                                continue;
                                            const QString baseUpd = marks.updated(ex.id);
                                            if (exists && (marks.dirty(ex.id) || marks.awaitingEcho(ex.id)) && !same
                                                && !baseUpd.isEmpty() && !remoteUpdated.isEmpty()
                                                && remoteUpdated > baseUpd) {
                                                self->notePullConflict(QStringLiteral("expenses"), key, ex.id,
                                                                       marks.generation(ex.id), remoteUpdated,
                                                                       expenseComparable(local), remoteComp, obj);
                                                continue;
                                            }
                                            if (!catalogRemoteWins(exists, same, marks.dirty(ex.id),
                                                                   marks.tombstoned(ex.id),
                                                                   marks.awaitingEcho(ex.id), baseUpd,
                                                                   remoteUpdated))
                                                continue;
                                            self->m_expenses->saveExpense(ex, CatalogWriteOrigin::Remote, remoteUpdated);
                                        }
                                        QStringList localIds;
                                        QStringList toDeleteLocally;
                                        for (const ExpenseEntry &have : self->m_expenses->expenses()) {
                                            localIds.append(have.id);
                                            if (!seen.contains(have.id)) {
                                                const CatalogSyncMarks marks = self->m_expenses->syncMarks();
                                                if (!marks.tombstoned(have.id)) {
                                                    if (isPbRecordId(have.id) && have.amount > 0.0
                                                        && !have.currency.trimmed().isEmpty()
                                                        && marks.acked(have.id) && marks.dirty(have.id)) {
                                                        self->noteDeletionConflict(
                                                            QStringLiteral("expenses"),
                                                            inflightKey(QLatin1Char('x'), have.id),
                                                            have.id, marks.generation(have.id));
                                                    } else if (prePullExps.contains(have.id)
                                                               && marks.acked(have.id)
                                                               && !marks.dirty(have.id)) {
                                                        toDeleteLocally.append(have.id);
                                                    }
                                                }
                                            }
                                        }
                                        for (const QString &goneId : toDeleteLocally) {
                                            self->m_expenses->removeExpense(goneId);
                                            self->m_expenses->syncMarks().dropTombstone(goneId);
                                        }
                                        finishLegacyPull(self->m_expenses->syncMarks(), localIds, seen);
                                        self->m_expenses->syncMarks().forgetMissingTombstones(seen);
                                    }
                                    self->syncStoreSnapshots();
                                    self->m_applyingRemote = false;
                                    self->pushOutstanding();

                                    QUrl refUrl(self->m_baseUrl);
                                    refUrl.setPath(QStringLiteral("/api/tp/reference"));
                                    QUrlQuery fq;
                                    fq.addQueryItem(QStringLiteral("subject_collection"),
                                                    QStringLiteral("currency"));
                                    fq.addQueryItem(QStringLiteral("subject_id"),
                                                    QStringLiteral("USD"));
                                    refUrl.setQuery(fq);
                                    self->m_router->get(refUrl, bearer, [done](const ArtworkReply &fReply) {
                                        if (fReply.status >= 200 && fReply.status < 300)
                                            applyCurrencyReferenceFacts(fReply.body);
                                        if (done)
                                            done(true, {});
                                    });
                                };

                                if (!self->m_expenses) {
                                    finishApply(QJsonArray(), false);
                                    return;
                                }
                                fetchCatalogList(
                                    self, self->m_router.get(), recordsUrl(base, QStringLiteral("expenses")), occQuery,
                                    bearer, [finishApply](bool expsOk, const QJsonArray &remoteExps, const QString &) {
                                        finishApply(remoteExps, expsOk);
                                    });
                            });
                    });
            });
    });
}
