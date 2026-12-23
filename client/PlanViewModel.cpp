#include "PlanViewModel.h"
#include "AppPaths.h"
#include "JsonFileStore.h"
#include "QmlSingleton.h"
#include "RecordId.h"
#include "SessionInstall.h"

#include "SegmentEditor.h"
#include "TripGateViewModel.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QStringList>
#include <QVariantMap>

namespace {

QString storageDirFor(const SegmentCatalogStore *store)
{
    if (!store || store->storagePath().isEmpty())
        return {};
    const QFileInfo info(store->storagePath());
    return info.isDir() ? info.absoluteFilePath() : info.absolutePath();
}

QString extrasPathFor(const SegmentCatalogStore *store)
{
    const QString dir = storageDirFor(store);
    if (dir.isEmpty())
        return {};
    return QDir(dir).filePath(QStringLiteral("segment_extras.json"));
}

QJsonObject loadExtras(const SegmentCatalogStore *store)
{
    const QString path = extrasPathFor(store);
    QJsonObject obj;
    if (!path.isEmpty())
        JsonFileStore::read(path, &obj);
    return obj;
}

void saveExtras(const SegmentCatalogStore *store, const QJsonObject &obj)
{
    const QString path = extrasPathFor(store);
    if (!path.isEmpty())
        JsonFileStore::write(path, obj);
}

QString formatDateRange(const QDate &start, const QDate &end)
{
    if (start.isValid() && end.isValid()) {
        return start.toString(QStringLiteral("dd MMM")) + QStringLiteral(" – ")
            + end.toString(QStringLiteral("dd MMM yyyy"));
    }
    if (start.isValid())
        return start.toString(QStringLiteral("dd MMM yyyy"));
    if (end.isValid())
        return end.toString(QStringLiteral("dd MMM yyyy"));
    return {};
}

QString formatOffsetLabel(int minutes, bool includeZero)
{
    if (minutes == 0)
        return includeZero ? QStringLiteral("UTC+0") : QString();
    const QChar sign = minutes > 0 ? QLatin1Char('+') : QLatin1Char('-');
    const int absMin = qAbs(minutes);
    const int hours = absMin / 60;
    const int mins = absMin % 60;
    if (mins == 0)
        return QStringLiteral("UTC%1%2").arg(sign).arg(hours);
    return QStringLiteral("UTC%1%2:%3")
        .arg(sign)
        .arg(hours)
        .arg(mins, 2, 10, QLatin1Char('0'));
}

QVariantList buildCodeLabelOptions(const QVector<QPair<QString, QString>> &pairs)
{
    QVariantList out;
    out.reserve(pairs.size());
    for (const auto &pair : pairs) {
        QVariantMap row;
        row.insert(QStringLiteral("code"), pair.first);
        row.insert(QStringLiteral("label"), pair.second);
        out.append(row);
    }
    return out;
}

} // namespace

UpcomingPortModel::UpcomingPortModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void UpcomingPortModel::setRows(const QVector<UpcomingPortView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int UpcomingPortModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_rows.size();
}

QVariant UpcomingPortModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return QVariant();

    const UpcomingPortView &row = m_rows.at(index.row());
    switch (role) {
    case PortTitleRole:
        return row.portTitle;
    case DateRole:
        return row.date;
    case VehicleNameRole:
        return row.vehicleName;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> UpcomingPortModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[PortTitleRole] = "portTitle";
    roles[DateRole] = "date";
    roles[VehicleNameRole] = "vehicleName";
    return roles;
}

SegmentListModel::SegmentListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void SegmentListModel::setRows(const QVector<SegmentRowView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int SegmentListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_rows.size();
}

QVariant SegmentListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const SegmentRowView &row = m_rows.at(index.row());
    switch (role) {
    case IdRole:
        return row.entry.id;
    case KindRole:
        return row.entry.kind;
    case KindLabelRole:
        return PlanViewModel::segmentKindLabel(row.entry.kind);
    case OperatorRole:
        return row.entry.operatorName;
    case VehicleRole:
        return row.vehicleName;
    case StartIsoRole:
        return row.entry.start.isValid() ? row.entry.start.toString(Qt::ISODate) : QString();
    case EndIsoRole:
        return row.entry.end.isValid() ? row.entry.end.toString(Qt::ISODate) : QString();
    case DateSpanRole:
        return row.dateSpan;
    case ClockOffsetMinRole:
        return row.clockOffsetMin;
    case ClockOffsetLabelRole:
        return row.clockOffsetLabel;
    case SummaryLineRole:
        return row.summaryLine;
    default:
        return {};
    }
}

QHash<int, QByteArray> SegmentListModel::roleNames() const
{
    return {
        {IdRole, "segmentId"},
        {KindRole, "kind"},
        {KindLabelRole, "kindLabel"},
        {OperatorRole, "operatorName"},
        {VehicleRole, "vehicleName"},
        {StartIsoRole, "startIso"},
        {EndIsoRole, "endIso"},
        {DateSpanRole, "dateSpan"},
        {ClockOffsetMinRole, "clockOffsetMin"},
        {ClockOffsetLabelRole, "clockOffsetLabel"},
        {SummaryLineRole, "summaryLine"},
    };
}

// defaultSegmentStore() is defined in PlanDefaultSegmentStore.cpp (TripPlannerSkin).

PlanViewModel::PlanViewModel(QObject *parent)
    : PlanViewModel(defaultSegmentStore(), parent)
{
    m_ownsSegments = false;
    TripGateViewModel *gate = TripGateViewModel::instance();
    if (gate) {
        auto syncFromGate = [this, gate]() {
            if (!gate->activeTripId().isEmpty()) {
                setActiveTrip(gate->activeTripId(), gate->activeTripName(),
                              gate->activeTripKind(), gate->activeTripStart(),
                              gate->activeTripEnd());
            }
        };
        connect(gate, &TripGateViewModel::activeTripChanged, this, syncFromGate);
        syncFromGate();
    }
}

PlanViewModel::PlanViewModel(SegmentCatalogStore *segments, QObject *parent)
    : QObject(parent)
    , m_segments(segments)
    , m_upcomingPorts(this)
    , m_segmentModel(this)
    , m_groupCabinsModel(
          {"cabinId", "cabinNumber", "deck", "shipName", "travelersLine", "notes", "summaryLine"},
          this)
    , m_meetingPointsModel(
          {"meetingId", "dayIso", "timeHhmm", "place", "fallbackNote", "whenPlaceLine"},
          this)
    , m_excursionTalliesModel(
          {"dayKey", "topActivity", "tallyLine", "splitParty", "splitSummaryLine", "voterCount"},
          this)
    , m_partyTasksModel(
          {"taskId", "item", "assignedTo", "done", "statusLabel", "taskLine"},
          this)
    , m_flightOptionsModel(
          {"optionId",
           "label",
           "airline",
           "route",
           "effectiveCostLine",
           "riskLevel",
           "riskDetailLine",
           "isLowRisk",
           "isHighRisk"},
          this)
    , m_cabinCandidatesModel(
          {"candidateId",
           "shipName",
           "cabinNumber",
           "deck",
           "zone",
           "side",
           "category",
           "score",
           "scoreBadgeLine",
           "headlineLine",
           "verticalNoiseLine",
           "motionLine",
           "sightlineLine",
           "proximityLine",
           "acousticLine",
           "prosLine",
           "consLine"},
          this)
{
    if (m_segments)
        connect(m_segments, &SegmentCatalogStore::segmentsChanged,
                this, &PlanViewModel::reloadSegments);
    syncModuleStorageDir();
    reloadSegments();
    refreshModules();
}

PlanViewModel *PlanViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<PlanViewModel>(engine, [] {
        auto *instance = new PlanViewModel(static_cast<QObject *>(nullptr));
        SessionInstall::fire(instance);
        return instance;
    });
}

void PlanViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_trips == repo)
        return;

    if (m_trips)
        disconnect(&m_trips->notifier(), nullptr, this, nullptr);

    m_trips = repo;

    if (m_trips) {
        connect(&m_trips->notifier(), &TripRepositorySignals::changed,
                this, &PlanViewModel::applySnapshot);
    }
    applySnapshot();
}

void PlanViewModel::setSegmentStore(SegmentCatalogStore *store)
{
    if (m_segments == store)
        return;
    if (m_segments)
        disconnect(m_segments, nullptr, this, nullptr);
    m_segments = store;
    if (m_segments)
        connect(m_segments, &SegmentCatalogStore::segmentsChanged,
                this, &PlanViewModel::reloadSegments);
    syncModuleStorageDir();
    reloadSegments();
    refreshModules();
}

void PlanViewModel::setPlanStorageDir(const QString &dirPath)
{
    m_explicitStorageDir = dirPath.trimmed();
    syncModuleStorageDir();
    refreshModules();
}

void PlanViewModel::setVotesFilePath(const QString &votesPath)
{
    m_groupService.setVotesFilePath(votesPath);
    reloadGroupModels();
}

void PlanViewModel::syncModuleStorageDir()
{
    QString dir = m_explicitStorageDir;
    if (dir.isEmpty())
        dir = storageDirFor(m_segments);
    if (dir.isEmpty())
        dir = AppPaths::appData();
    m_groupService.setStorageDir(dir);
    m_flightService.setStorageDir(dir);
    m_cabinService.setStorageDir(dir);
}

QAbstractItemModel *PlanViewModel::upcomingPorts() const
{
    return const_cast<UpcomingPortModel *>(&m_upcomingPorts);
}

QAbstractItemModel *PlanViewModel::segments() const
{
    return const_cast<SegmentListModel *>(&m_segmentModel);
}

QAbstractItemModel *PlanViewModel::groupCabins() const
{
    return const_cast<PlanMapListModel *>(&m_groupCabinsModel);
}

QAbstractItemModel *PlanViewModel::meetingPoints() const
{
    return const_cast<PlanMapListModel *>(&m_meetingPointsModel);
}

QAbstractItemModel *PlanViewModel::excursionTallies() const
{
    return const_cast<PlanMapListModel *>(&m_excursionTalliesModel);
}

QAbstractItemModel *PlanViewModel::partyTasks() const
{
    return const_cast<PlanMapListModel *>(&m_partyTasksModel);
}

QAbstractItemModel *PlanViewModel::flightOptions() const
{
    return const_cast<PlanMapListModel *>(&m_flightOptionsModel);
}

QAbstractItemModel *PlanViewModel::cabinCandidates() const
{
    return const_cast<PlanMapListModel *>(&m_cabinCandidatesModel);
}

int PlanViewModel::segmentCount() const
{
    return m_segmentModel.rowCount();
}

bool PlanViewModel::hasSailSegment() const
{
    if (!m_segments || m_activeTripId.isEmpty())
        return false;
    for (const SegmentCatalogEntry &s : m_segments->forTrip(m_activeTripId)) {
        if (s.kind == QLatin1String("sail"))
            return true;
    }
    return false;
}

QVariantList PlanViewModel::segmentKindOptions() const
{
    QVariantList out;
    const QStringList kinds = {QStringLiteral("sail"), QStringLiteral("flight"),
                               QStringLiteral("stay"), QStringLiteral("drive")};
    for (const QString &k : kinds) {
        QVariantMap row;
        row.insert(QStringLiteral("kind"), k);
        row.insert(QStringLiteral("label"), segmentKindLabel(k));
        out.append(row);
    }
    return out;
}

QVariantList PlanViewModel::cabinZoneOptions() const
{
    return buildCodeLabelOptions({
        {QStringLiteral("fore"), QStringLiteral("Fore")},
        {QStringLiteral("mid_fore"), QStringLiteral("Mid-fore")},
        {QStringLiteral("mid"), QStringLiteral("Midship")},
        {QStringLiteral("mid_aft"), QStringLiteral("Mid-aft")},
        {QStringLiteral("aft"), QStringLiteral("Aft")},
    });
}

QVariantList PlanViewModel::cabinSideOptions() const
{
    return buildCodeLabelOptions({
        {QStringLiteral("port"), QStringLiteral("Port")},
        {QStringLiteral("starboard"), QStringLiteral("Starboard")},
    });
}

QVariantList PlanViewModel::cabinCategoryOptions() const
{
    return buildCodeLabelOptions({
        {QStringLiteral("inside"), QStringLiteral("Inside")},
        {QStringLiteral("oceanview"), QStringLiteral("Oceanview")},
        {QStringLiteral("balcony"), QStringLiteral("Balcony")},
        {QStringLiteral("club_balcony"), QStringLiteral("Club Balcony")},
        {QStringLiteral("haven"), QStringLiteral("Haven")},
    });
}

void PlanViewModel::refresh()
{
    if (m_trips)
        m_trips->refresh();
    refreshModules();
}

void PlanViewModel::refreshModules()
{
    syncModuleStorageDir();
    reloadGroupModels();
    reloadFlightModels();
    reloadCabinModels();
}

void PlanViewModel::setActiveTrip(const QString &id, const QString &name,
                                  const QString &kind, const QString &startIso,
                                  const QString &endIso)
{
    m_activeTripId = id;
    m_tripName = name;
    m_tripKindLabel = TripGateViewModel::kindLabel(kind);
    const QDate start = QDate::fromString(startIso, Qt::ISODate);
    const QDate end = QDate::fromString(endIso, Qt::ISODate);
    if (start.isValid() && end.isValid()) {
        m_tripDateSpan = start.toString(QStringLiteral("dd MMM")) + QStringLiteral(" – ")
            + end.toString(QStringLiteral("dd MMM yyyy"));
    } else if (start.isValid()) {
        m_tripDateSpan = start.toString(QStringLiteral("dd MMM yyyy"));
    } else {
        m_tripDateSpan.clear();
    }
    reloadSegments();
    refreshModules();
    emit tripChromeChanged();
}

bool PlanViewModel::isKnownSegmentKind(const QString &kind)
{
    return SegmentEditor::isKnownKind(kind);
}

QString PlanViewModel::segmentKindLabel(const QString &kind)
{
    if (kind == QLatin1String("sail"))
        return QStringLiteral("Cruise");
    if (kind == QLatin1String("flight"))
        return QStringLiteral("Flight");
    if (kind == QLatin1String("drive"))
        return QStringLiteral("Drive");
    if (kind == QLatin1String("stay"))
        return QStringLiteral("Stay");
    return kind;
}

QString PlanViewModel::addCruise(const QString &operatorName)
{
    if (hasSailSegment()) {
        for (const SegmentCatalogEntry &s : m_segments->forTrip(m_activeTripId)) {
            if (s.kind == QLatin1String("sail"))
                return s.id;
        }
    }
    return addSegment(QStringLiteral("sail"), operatorName);
}

QString PlanViewModel::addFlightSegment()
{
    const QString id = addSegment(QStringLiteral("flight"), QString());
    emit openFlightSheet();
    return id;
}

QString PlanViewModel::addStaySegment()
{
    const QString id = addSegment(QStringLiteral("stay"), QString());
    emit openHotelSheet();
    return id;
}

void PlanViewModel::requestFlightSheet()
{
    emit openFlightSheet();
}

void PlanViewModel::requestHotelSheet()
{
    emit openHotelSheet();
}

QString PlanViewModel::addDriveSegment()
{
    return addSegment(QStringLiteral("drive"), QString());
}

QString PlanViewModel::formatClockOffset(int minutes) const
{
    return formatOffsetLabel(minutes, true);
}

QString PlanViewModel::saveSegmentDetails(const QString &segmentId,
                                          const QString &kind,
                                          const QString &operatorName,
                                          const QString &vehicleName,
                                          const QString &startIso,
                                          const QString &endIso,
                                          int clockOffsetMin)
{
    if (!m_segments || m_activeTripId.isEmpty() || !isKnownSegmentKind(kind))
        return {};

    SegmentCatalogEntry seg;
    const QString trimmedId = segmentId.trimmed();
    if (!trimmedId.isEmpty()) {
        for (const SegmentCatalogEntry &existing : m_segments->forTrip(m_activeTripId)) {
            if (existing.id == trimmedId) {
                seg = existing;
                break;
            }
        }
    }
    if (seg.id.isEmpty())
        seg.id = newPbRecordId();
    seg.tripId = m_activeTripId;
    seg.kind = kind;
    seg.operatorName = operatorName.trimmed();
    seg.start = QDate::fromString(startIso.trimmed(), Qt::ISODate);
    seg.end = QDate::fromString(endIso.trimmed(), Qt::ISODate);
    if (seg.start.isValid() && seg.end.isValid() && seg.end < seg.start)
        seg.end = seg.start;

    QJsonObject extras = loadExtras(m_segments);
    QJsonObject itemExtra;
    itemExtra.insert(QStringLiteral("vehicleName"), vehicleName.trimmed());
    itemExtra.insert(QStringLiteral("clockOffsetMin"), clockOffsetMin);
    extras.insert(seg.id, itemExtra);
    saveExtras(m_segments, extras);

    m_segments->saveSegment(seg);
    reloadSegments();

    if (m_segments == defaultSegmentStore()) {
        if (TripGateViewModel *gate = TripGateViewModel::instance()) {
            if (gate->syncFixtureTrip() && gate->activeTripId() == m_activeTripId)
                gate->syncActiveTripToFixture();
        }
    }
    return seg.id;
}

bool PlanViewModel::removeSegment(const QString &id)
{
    if (!m_segments || id.trimmed().isEmpty())
        return false;
    const QString target = id.trimmed();
    const int before = m_segments->segments().size();
    m_segments->removeSegment(target);
    if (m_segments->segments().size() < before) {
        QJsonObject extras = loadExtras(m_segments);
        if (extras.contains(target)) {
            extras.remove(target);
            saveExtras(m_segments, extras);
        }
        return true;
    }
    return false;
}

QString PlanViewModel::saveGroupCabin(const QString &id,
                                      const QString &cabinNumber,
                                      const QString &deck,
                                      const QString &shipName,
                                      const QString &travelersCsv,
                                      const QString &notes)
{
    syncModuleStorageDir();
    GroupCabinAssignment entry;
    entry.id = id;
    entry.cabinNumber = cabinNumber;
    entry.deck = deck;
    entry.shipName = shipName;
    entry.travelers = GroupCoordinationService::splitTravelersCsv(travelersCsv);
    entry.notes = notes;
    const QString savedId = m_groupService.saveCabinAssignment(m_activeTripId, entry);
    if (!savedId.isEmpty())
        reloadGroupModels();
    return savedId;
}

bool PlanViewModel::removeGroupCabin(const QString &id)
{
    syncModuleStorageDir();
    if (!m_groupService.removeCabinAssignment(m_activeTripId, id))
        return false;
    reloadGroupModels();
    return true;
}

QString PlanViewModel::saveMeetingPoint(const QString &id,
                                        const QString &dayIso,
                                        const QString &timeHhmm,
                                        const QString &place,
                                        const QString &fallbackNote)
{
    syncModuleStorageDir();
    GroupMeetingPoint pt;
    pt.id = id;
    pt.dayIso = dayIso;
    pt.timeHhmm = timeHhmm;
    pt.place = place;
    pt.fallbackNote = fallbackNote;
    const QString savedId = m_groupService.saveMeetingPoint(m_activeTripId, pt);
    if (!savedId.isEmpty())
        reloadGroupModels();
    return savedId;
}

bool PlanViewModel::removeMeetingPoint(const QString &id)
{
    syncModuleStorageDir();
    if (!m_groupService.removeMeetingPoint(m_activeTripId, id))
        return false;
    reloadGroupModels();
    return true;
}

QString PlanViewModel::recordGroupVote(const QString &dayKey,
                                       const QString &traveler,
                                       const QString &activity,
                                       int rank)
{
    syncModuleStorageDir();
    const QString savedId =
        m_groupService.recordExcursionBallot(m_activeTripId, dayKey, traveler, activity, rank);
    if (!savedId.isEmpty())
        reloadGroupModels();
    return savedId;
}

QString PlanViewModel::savePartyTask(const QString &id,
                                     const QString &item,
                                     const QString &assignedTo)
{
    syncModuleStorageDir();
    GroupPartyTask task;
    task.id = id;
    task.item = item;
    task.assignedTo = assignedTo;
    const QString savedId = m_groupService.savePartyTask(m_activeTripId, task);
    if (!savedId.isEmpty())
        reloadGroupModels();
    return savedId;
}

bool PlanViewModel::togglePartyTask(const QString &id)
{
    syncModuleStorageDir();
    if (!m_groupService.togglePartyTaskDone(m_activeTripId, id))
        return false;
    reloadGroupModels();
    return true;
}

bool PlanViewModel::removePartyTask(const QString &id)
{
    syncModuleStorageDir();
    if (!m_groupService.removePartyTask(m_activeTripId, id))
        return false;
    reloadGroupModels();
    return true;
}

QString PlanViewModel::saveFlightOption(const QString &id,
                                        const QString &label,
                                        const QString &airline,
                                        const QString &route,
                                        double priceUsd,
                                        int stops,
                                        int shortestLayoverMin,
                                        int arrivalDaysBeforeEmbark,
                                        double arrivalHour,
                                        double allAboardHour,
                                        double hotelCostUsd,
                                        bool isDisembarkReturn,
                                        double departureHour,
                                        double gangwayOpenHour)
{
    syncModuleStorageDir();
    FlightSandboxOption opt;
    opt.id = id;
    opt.label = label;
    opt.airline = airline;
    opt.route = route;
    opt.priceUsd = priceUsd;
    opt.stops = stops;
    opt.shortestLayoverMin = shortestLayoverMin;
    opt.arrivalDaysBeforeEmbark = arrivalDaysBeforeEmbark;
    opt.arrivalHour = arrivalHour;
    opt.allAboardHour = allAboardHour;
    opt.hotelCostUsd = hotelCostUsd;
    opt.isDisembarkReturn = isDisembarkReturn;
    opt.departureHour = departureHour;
    opt.gangwayOpenHour = gangwayOpenHour;
    const QString savedId = m_flightService.saveOption(m_activeTripId, opt);
    if (!savedId.isEmpty())
        reloadFlightModels();
    return savedId;
}

bool PlanViewModel::removeFlightOption(const QString &id)
{
    syncModuleStorageDir();
    if (!m_flightService.removeOption(m_activeTripId, id))
        return false;
    reloadFlightModels();
    return true;
}

QString PlanViewModel::saveCabinCandidate(const QString &id,
                                          const QString &shipName,
                                          const QString &cabinNumber,
                                          int deck,
                                          const QString &zone,
                                          const QString &side,
                                          const QString &category,
                                          bool connectingDoor,
                                          bool travelingWithAdjoining)
{
    syncModuleStorageDir();
    CabinCandidateInput c;
    c.id = id;
    c.shipName = shipName;
    c.cabinNumber = cabinNumber;
    c.deck = deck;
    c.zone = zone;
    c.side = side;
    c.category = category;
    c.connectingDoor = connectingDoor;
    c.travelingWithAdjoining = travelingWithAdjoining;
    const QString savedId = m_cabinService.saveCandidate(m_activeTripId, c);
    if (!savedId.isEmpty())
        reloadCabinModels();
    return savedId;
}

bool PlanViewModel::removeCabinCandidate(const QString &id)
{
    syncModuleStorageDir();
    if (!m_cabinService.removeCandidate(m_activeTripId, id))
        return false;
    reloadCabinModels();
    return true;
}

QVariantMap PlanViewModel::previewCabinScore(const QString &shipName,
                                             const QString &cabinNumber,
                                             int deck,
                                             const QString &zone,
                                             const QString &side,
                                             const QString &category,
                                             bool connectingDoor,
                                             bool travelingWithAdjoining) const
{
    CabinCandidateInput c;
    c.shipName = shipName;
    c.cabinNumber = cabinNumber;
    c.deck = deck;
    c.zone = zone;
    c.side = side;
    c.category = category;
    c.connectingDoor = connectingDoor;
    c.travelingWithAdjoining = travelingWithAdjoining;
    const CabinScoreReport rep = CabinScorerService::scoreCabin(c);

    QVariantMap out;
    out.insert(QStringLiteral("score"), rep.overallScore);
    out.insert(QStringLiteral("verticalNoiseNote"), rep.verticalNoiseNote);
    out.insert(QStringLiteral("motionNote"), rep.motionNote);
    out.insert(QStringLiteral("sightlineNote"), rep.sightlineNote);
    out.insert(QStringLiteral("proximityNote"), rep.proximityNote);
    out.insert(QStringLiteral("acousticBleedNote"), rep.acousticBleedNote);
    out.insert(QStringLiteral("pros"), rep.pros);
    out.insert(QStringLiteral("cons"), rep.cons);
    return out;
}

QString PlanViewModel::addSegment(const QString &kind, const QString &operatorName)
{
    const QString id = SegmentEditor::add(m_segments, m_activeTripId, kind, operatorName);
    if (!id.isEmpty() && !operatorName.trimmed().isEmpty() && m_segments == defaultSegmentStore()) {
        if (TripGateViewModel *gate = TripGateViewModel::instance()) {
            if (gate->syncFixtureTrip() && gate->activeTripId() == m_activeTripId)
                gate->syncActiveTripToFixture();
        }
    }
    return id;
}

void PlanViewModel::reloadSegments()
{
    const QVector<SegmentCatalogEntry> entries =
        (m_segments && !m_activeTripId.isEmpty()) ? m_segments->forTrip(m_activeTripId)
                                                  : QVector<SegmentCatalogEntry>{};
    const QJsonObject extras = loadExtras(m_segments);
    QVector<SegmentRowView> rows;
    rows.reserve(entries.size());
    for (const SegmentCatalogEntry &entry : entries) {
        SegmentRowView row;
        row.entry = entry;
        const QJsonObject itemExtra = extras.value(entry.id).toObject();
        row.vehicleName = itemExtra.value(QStringLiteral("vehicleName")).toString().trimmed();
        row.clockOffsetMin = itemExtra.value(QStringLiteral("clockOffsetMin")).toInt(0);
        row.dateSpan = formatDateRange(entry.start, entry.end);
        row.clockOffsetLabel = formatOffsetLabel(row.clockOffsetMin, false);

        QStringList parts;
        if (!entry.operatorName.trimmed().isEmpty())
            parts.append(entry.operatorName.trimmed());
        if (!row.vehicleName.isEmpty())
            parts.append(row.vehicleName);
        if (!row.dateSpan.isEmpty())
            parts.append(row.dateSpan);
        if (!row.clockOffsetLabel.isEmpty())
            parts.append(row.clockOffsetLabel);
        row.summaryLine = parts.join(QStringLiteral(" · "));
        rows.append(row);
    }
    m_segmentModel.setRows(rows);
    emit segmentsChanged();
}

void PlanViewModel::reloadGroupModels()
{
    QVector<QVariantMap> cabinRows;
    if (!m_activeTripId.isEmpty()) {
        for (const GroupCabinAssignment &c : m_groupService.cabinAssignments(m_activeTripId)) {
            QVariantMap row;
            const QString travelersLine = c.travelers.join(QStringLiteral(", "));
            QStringList summaryParts;
            summaryParts.append(QStringLiteral("Cabin %1").arg(c.cabinNumber));
            if (!c.deck.isEmpty())
                summaryParts.append(QStringLiteral("Deck %1").arg(c.deck));
            if (!c.shipName.isEmpty())
                summaryParts.append(c.shipName);
            if (!travelersLine.isEmpty())
                summaryParts.append(travelersLine);

            row.insert(QStringLiteral("cabinId"), c.id);
            row.insert(QStringLiteral("cabinNumber"), c.cabinNumber);
            row.insert(QStringLiteral("deck"), c.deck);
            row.insert(QStringLiteral("shipName"), c.shipName);
            row.insert(QStringLiteral("travelersLine"), travelersLine);
            row.insert(QStringLiteral("notes"), c.notes);
            row.insert(QStringLiteral("summaryLine"), summaryParts.join(QStringLiteral(" · ")));
            cabinRows.append(row);
        }
    }
    m_groupCabinsModel.setRows(cabinRows);

    QVector<QVariantMap> meetingRows;
    if (!m_activeTripId.isEmpty()) {
        for (const GroupMeetingPoint &pt : m_groupService.meetingPoints(m_activeTripId)) {
            QVariantMap row;
            QStringList headParts;
            if (!pt.dayIso.isEmpty())
                headParts.append(pt.dayIso);
            if (!pt.timeHhmm.isEmpty())
                headParts.append(pt.timeHhmm);
            headParts.append(pt.place);

            row.insert(QStringLiteral("meetingId"), pt.id);
            row.insert(QStringLiteral("dayIso"), pt.dayIso);
            row.insert(QStringLiteral("timeHhmm"), pt.timeHhmm);
            row.insert(QStringLiteral("place"), pt.place);
            row.insert(QStringLiteral("fallbackNote"), pt.fallbackNote);
            row.insert(QStringLiteral("whenPlaceLine"), headParts.join(QStringLiteral(" · ")));
            meetingRows.append(row);
        }
    }
    m_meetingPointsModel.setRows(meetingRows);

    QVector<QVariantMap> tallyRows;
    for (const GroupExcursionDayTally &t : m_groupService.excursionTallies(m_activeTripId)) {
        QVariantMap row;
        row.insert(QStringLiteral("dayKey"), t.dayKey);
        row.insert(QStringLiteral("topActivity"), t.topActivity);
        row.insert(QStringLiteral("tallyLine"), t.tallyLine);
        row.insert(QStringLiteral("splitParty"), t.splitParty);
        row.insert(QStringLiteral("splitSummaryLine"), t.splitSummaryLine);
        row.insert(QStringLiteral("voterCount"), t.voterCount);
        tallyRows.append(row);
    }
    m_excursionTalliesModel.setRows(tallyRows);
    m_splitPartyOverview = m_groupService.splitPartyOverview(m_activeTripId);

    QVector<QVariantMap> taskRows;
    if (!m_activeTripId.isEmpty()) {
        for (const GroupPartyTask &task : m_groupService.partyTasks(m_activeTripId)) {
            QVariantMap row;
            const QString taskLine = task.assignedTo.isEmpty()
                ? task.item
                : QStringLiteral("%1 · %2").arg(task.item, task.assignedTo);
            row.insert(QStringLiteral("taskId"), task.id);
            row.insert(QStringLiteral("item"), task.item);
            row.insert(QStringLiteral("assignedTo"), task.assignedTo);
            row.insert(QStringLiteral("done"), task.done);
            row.insert(QStringLiteral("statusLabel"),
                       task.done ? QStringLiteral("Done") : QStringLiteral("To do"));
            row.insert(QStringLiteral("taskLine"), taskLine);
            taskRows.append(row);
        }
    }
    m_partyTasksModel.setRows(taskRows);

    emit groupChanged();
}

void PlanViewModel::reloadFlightModels()
{
    QVector<QVariantMap> rows;
    if (!m_activeTripId.isEmpty()) {
        for (const FlightOptionEvaluation &e : m_flightService.evaluatedOptions(m_activeTripId)) {
            QVariantMap row;
            QString costLine = QStringLiteral("$%1 total").arg(qRound(e.effectiveCostUsd));
            if (e.option.arrivalDaysBeforeEmbark > 0 && !e.option.isDisembarkReturn) {
                costLine += QStringLiteral(" ($%1 air + %2n hotel)")
                                .arg(qRound(e.option.priceUsd))
                                .arg(e.option.arrivalDaysBeforeEmbark);
            }
            row.insert(QStringLiteral("optionId"), e.option.id);
            row.insert(QStringLiteral("label"), e.option.label);
            row.insert(QStringLiteral("airline"), e.option.airline);
            row.insert(QStringLiteral("route"), e.option.route);
            row.insert(QStringLiteral("effectiveCostLine"), costLine);
            row.insert(QStringLiteral("riskLevel"), e.riskLevel);
            row.insert(QStringLiteral("riskDetailLine"), e.riskDetailLine);
            row.insert(QStringLiteral("isLowRisk"), e.riskRank == 0);
            row.insert(QStringLiteral("isHighRisk"), e.riskRank == 2);
            rows.append(row);
        }
    }
    m_flightOptionsModel.setRows(rows);
    m_bestOptionSummaryLine = m_flightService.bestOptionSummaryLine(m_activeTripId);
    emit flightsChanged();
}

void PlanViewModel::reloadCabinModels()
{
    QVector<QVariantMap> rows;
    if (!m_activeTripId.isEmpty()) {
        for (const CabinScoreReport &rep : m_cabinService.rankedReports(m_activeTripId)) {
            QVariantMap row;
            const QString headline = QStringLiteral("%1 · Cabin %2 · Deck %3 (%4, %5)")
                                         .arg(rep.candidate.shipName,
                                              rep.candidate.cabinNumber,
                                              QString::number(rep.candidate.deck),
                                              rep.candidate.zone,
                                              rep.candidate.category);
            row.insert(QStringLiteral("candidateId"), rep.candidate.id);
            row.insert(QStringLiteral("shipName"), rep.candidate.shipName);
            row.insert(QStringLiteral("cabinNumber"), rep.candidate.cabinNumber);
            row.insert(QStringLiteral("deck"), rep.candidate.deck);
            row.insert(QStringLiteral("zone"), rep.candidate.zone);
            row.insert(QStringLiteral("side"), rep.candidate.side);
            row.insert(QStringLiteral("category"), rep.candidate.category);
            row.insert(QStringLiteral("score"), rep.overallScore);
            row.insert(QStringLiteral("scoreBadgeLine"),
                       QStringLiteral("%1 / 100").arg(rep.overallScore));
            row.insert(QStringLiteral("headlineLine"), headline);
            row.insert(QStringLiteral("verticalNoiseLine"), rep.verticalNoiseNote);
            row.insert(QStringLiteral("motionLine"), rep.motionNote);
            row.insert(QStringLiteral("sightlineLine"), rep.sightlineNote);
            row.insert(QStringLiteral("proximityLine"), rep.proximityNote);
            row.insert(QStringLiteral("acousticLine"), rep.acousticBleedNote);
            row.insert(QStringLiteral("prosLine"), rep.pros.join(QStringLiteral(" · ")));
            row.insert(QStringLiteral("consLine"), rep.cons.join(QStringLiteral(" · ")));
            rows.append(row);
        }
    }
    m_cabinCandidatesModel.setRows(rows);
    m_cabinComparisonSummaryLine = m_cabinService.comparisonSummaryLine(m_activeTripId);
    emit cabinsChanged();
}

void PlanViewModel::applySnapshot()
{
    if (!m_trips) {
        m_totalDays = 0;
        m_seaDays = 0;
        m_portDays = 0;
        m_currentDayNumber = 0;
        m_portsVisited = 0;
        m_upcomingPorts.setRows({});
        emit dataChanged();
        return;
    }

    const QVector<DayRow> days = m_trips->days();
    const DayRow *visible = m_trips->visibleDay();

    m_totalDays = days.size();

    int seaCount = 0;
    int portCount = 0;

    for (const DayRow &day : days) {
        if (day.kind == QStringLiteral("sea"))
            ++seaCount;
        else if (day.kind == QStringLiteral("port"))
            ++portCount;
    }

    m_seaDays = seaCount;
    m_portDays = portCount;

    m_currentDayNumber = visible ? visible->dayNumber : 0;

    QDate liveDate = m_trips->snapshot().visible.liveDate;

    int visited = 0;
    QVector<UpcomingPortView> upcoming;

    for (const DayRow &day : days) {
        if (day.kind != QStringLiteral("port"))
            continue;

        if (liveDate.isValid() && day.date <= liveDate) {
            ++visited;
        } else {
            upcoming.append({day.portTitle, day.date, day.vehicleName});
        }
    }

    m_portsVisited = visited;
    m_upcomingPorts.setRows(upcoming);

    emit dataChanged();
}
