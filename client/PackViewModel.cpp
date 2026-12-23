#include "PackViewModel.h"
#include "PackRowsBuilder.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "PackItemStore.h"
#include "RecordId.h"
#include "TravelerId.h"
#include "TripGateViewModel.h"
#include "prepare/LuggageBalanceCalculator.h"
#include "prepare/PortClimateAdvisoryService.h"
#include "ui/Formats.h"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>

PackLineModel::PackLineModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void PackLineModel::setRows(const QVector<PackLineView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int PackLineModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant PackLineModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const PackLineView &row = m_rows.at(index.row());
    switch (role) {
    case ItemIdRole:
        return row.itemId;
    case NameRole:
        return row.name;
    case PackedRole:
        return row.packed;
    case WornRole:
        return row.worn;
    case CoverCountRole:
        return row.coverCount;
    case ReasonRole:
        return row.reason;
    case WhyLeadRole:
        return row.whyLead;
    case WhyRestRole:
        return row.whyRest;
    case CategoryRole:
        return row.category;
    case LockedRole:
        return row.locked;
    case IsCustomRole:
        return row.isCustom;
    case WeightKgRole:
        return row.weightKg;
    default:
        return {};
    }
}

QHash<int, QByteArray> PackLineModel::roleNames() const
{
    return {{ItemIdRole, "itemId"},
            {NameRole, "name"},
            {PackedRole, "packed"},
            {WornRole, "worn"},
            {CoverCountRole, "coverCount"},
            {ReasonRole, "reason"},
            {WhyLeadRole, "whyLead"},
            {WhyRestRole, "whyRest"},
            {CategoryRole, "category"},
            {LockedRole, "locked"},
            {IsCustomRole, "isCustom"},
            {WeightKgRole, "weightKg"}};
}

PackLeaveModel::PackLeaveModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void PackLeaveModel::setRows(const QVector<PackLeaveView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int PackLeaveModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant PackLeaveModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const PackLeaveView &row = m_rows.at(index.row());
    switch (role) {
    case NameRole:
        return row.name;
    case ReasonRole:
        return row.reason;
    case WhyLeadRole:
        return row.whyLead;
    case WhyRestRole:
        return row.whyRest;
    default:
        return {};
    }
}

QHash<int, QByteArray> PackLeaveModel::roleNames() const
{
    return {{NameRole, "name"},
            {ReasonRole, "reason"},
            {WhyLeadRole, "whyLead"},
            {WhyRestRole, "whyRest"}};
}

PackGapModel::PackGapModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void PackGapModel::setRows(const QVector<PackGapView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int PackGapModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant PackGapModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const PackGapView &row = m_rows.at(index.row());
    switch (role) {
    case ReasonRole:
        return row.reason;
    case WhyLeadRole:
        return row.whyLead;
    case WhyRestRole:
        return row.whyRest;
    default:
        return {};
    }
}

QHash<int, QByteArray> PackGapModel::roleNames() const
{
    return {{ReasonRole, "reason"}, {WhyLeadRole, "whyLead"}, {WhyRestRole, "whyRest"}};
}

PackViewModel::PackViewModel(QObject *parent)
    : QObject(parent)
    , m_lines(this)
    , m_leave(this)
    , m_gaps(this)
{
}

PackViewModel *PackViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<PackViewModel>(engine, [] {
        auto *instance = new PackViewModel(nullptr);
        instance->setCustomStore(PackItemStore::defaultStore());
        if (TripGateViewModel *gate = TripGateViewModel::instance()) {
            instance->setActiveTripId(gate->activeTripId());
            QObject::connect(gate, &TripGateViewModel::tripActivated, instance,
                             [instance](const QString &tripId) {
                                 instance->setActiveTripId(tripId);
                             });
        }
        SessionInstall::fire(instance);
        return instance;
    });
}

void PackViewModel::setCustomStore(PackItemStore *store)
{
    if (m_customStore == store)
        return;
    if (m_customStore)
        QObject::disconnect(m_customStore, nullptr, this, nullptr);
    m_customStore = store;
    if (m_customStore) {
        QObject::connect(m_customStore, &PackItemStore::itemsChanged, this,
                         [this] { applySnapshot(); });
    }
    applySnapshot();
}

void PackViewModel::setActiveTripId(const QString &tripId)
{
    const QString trimmed = tripId.trimmed();
    if (m_activeTripId == trimmed)
        return;
    m_activeTripId = trimmed;
    applySnapshot();
}

void PackViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_trips == repo)
        return;
    if (m_trips)
        QObject::disconnect(&m_trips->notifier(), nullptr, this, nullptr);
    m_trips = repo;
    if (m_trips) {
        QObject::connect(&m_trips->notifier(), &TripRepositorySignals::changed, this,
                         [this] { applySnapshot(); });
        QObject::connect(&m_trips->notifier(), &TripRepositorySignals::writeRefused, this,
                         [this] { applySnapshot(); });
    }
    applySnapshot();
}

QAbstractItemModel *PackViewModel::lines() const
{
    return const_cast<PackLineModel *>(&m_lines);
}

QAbstractItemModel *PackViewModel::leaveOut() const
{
    return const_cast<PackLeaveModel *>(&m_leave);
}

QAbstractItemModel *PackViewModel::gaps() const
{
    return const_cast<PackGapModel *>(&m_gaps);
}

bool PackViewModel::isEmpty() const
{
    return m_lines.rowCount() == 0 && m_gaps.rowCount() == 0;
}

QString PackViewModel::emptyLine() const
{
    if (!isEmpty())
        return {};
    if (m_emptyKind == QLatin1String("items"))
        return QStringLiteral("No items in this plan.");
    return QStringLiteral("No plan on the server.");
}

QString PackViewModel::takeLabel() const
{
    return QStringLiteral("Take %1").arg(m_lines.rowCount());
}

QString PackViewModel::leaveLabel() const
{
    return QStringLiteral("Leave %1").arg(m_leave.rowCount());
}

void PackViewModel::setLeaveOpen(bool open)
{
    if (m_leaveOpen == open)
        return;
    m_leaveOpen = open;
    emit leaveOpenChanged();
}

int PackViewModel::gapCount() const
{
    return m_gaps.rowCount();
}

QString PackViewModel::gapBanner() const
{
    const int n = gapCount();
    if (n <= 0)
        return {};
    if (n == 1)
        return QStringLiteral("1 gap");
    return QStringLiteral("%1 gaps").arg(n);
}

QString PackViewModel::travelerLabel() const
{
    return m_travelerLabel;
}

bool PackViewModel::hasOtherTraveler() const
{
    return m_hasOtherTraveler;
}

QString PackViewModel::packState() const
{
    return m_packState;
}

bool PackViewModel::canEdit() const
{
    if (m_canEdit)
        return true;
    if (m_customStore && !m_customStore->forTrip(m_activeTripId).isEmpty())
        return true;
    for (const CustomPackItem &ep : m_ephemeralItems) {
        if (ep.tripId == m_activeTripId)
            return true;
    }
    return false;
}

QString PackViewModel::writeMessage() const
{
    return m_writeMessage;
}

QString PackViewModel::fixtureBanner() const
{
    return {};
}

QString PackViewModel::estimatedWeightLine() const
{
    return QString::number(totalEstimatedWeightKg(), 'f', 1) + QStringLiteral(" kg est.");
}

void PackViewModel::setSelectedCategory(const QString &category)
{
    const QString cleaned = category.trimmed().isEmpty()
        ? QStringLiteral("essential")
        : category.trimmed().toLower();
    if (m_selectedCategory == cleaned)
        return;
    m_selectedCategory = cleaned;
    emit selectedCategoryChanged();
}

QStringList PackViewModel::categoryChoices() const
{
    return {
        QStringLiteral("essential"),
        QStringLiteral("tops"),
        QStringLiteral("bottoms"),
        QStringLiteral("outerwear"),
        QStringLiteral("formal"),
        QStringLiteral("shoes"),
        QStringLiteral("electronics"),
        QStringLiteral("health")
    };
}

void PackViewModel::refresh()
{
    applySnapshot();
    if (m_trips)
        m_trips->refreshPack();
}

void PackViewModel::setPacked(const QString &itemId, bool packed)
{
    if (m_customStore && m_customStore->contains(itemId)) {
        m_customStore->setPacked(itemId, packed);
        return;
    }
    for (int i = 0; i < m_ephemeralItems.size(); ++i) {
        if (m_ephemeralItems.at(i).id == itemId) {
            m_ephemeralItems[i].packed = packed;
            applySnapshot();
            return;
        }
    }
    if (!m_trips || !m_canEdit)
        return;
    m_trips->setPacked(itemId, packed);
}

QString PackViewModel::addCustomItem(const QString &name, const QString &category)
{
    const QString trimmedName = name.trimmed();
    if (trimmedName.isEmpty())
        return {};

    checkProhibitedItem(trimmedName);

    CustomPackItem item;
    item.id = newPbRecordId();
    item.tripId = m_activeTripId;
    item.name = trimmedName;
    item.category = category.trimmed().isEmpty() ? QStringLiteral("essential") : category.trimmed().toLower();
    item.packed = false;
    item.locked = false;
    item.generated = false;
    item.weightKg = TripPlanner::LuggageBalanceCalculator::estimateItemWeightKg(item.category);
    item.coverCount = 1;

    if (m_customStore) {
        m_customStore->saveItem(item);
    } else {
        m_ephemeralItems.append(item);
        applySnapshot();
    }
    return item.id;
}

void PackViewModel::removeCustomItem(const QString &itemId)
{
    const QString trimmed = itemId.trimmed();
    if (trimmed.isEmpty())
        return;
    if (m_customStore) {
        m_customStore->removeItem(trimmed);
        return;
    }
    const auto before = m_ephemeralItems.size();
    m_ephemeralItems.erase(std::remove_if(m_ephemeralItems.begin(), m_ephemeralItems.end(),
                                          [&trimmed](const CustomPackItem &i) { return i.id == trimmed; }),
                           m_ephemeralItems.end());
    m_ephemeralLocks.remove(trimmed);
    if (m_ephemeralItems.size() != before)
        applySnapshot();
}

void PackViewModel::toggleItemLocked(const QString &itemId)
{
    const QString trimmed = itemId.trimmed();
    if (trimmed.isEmpty())
        return;

    const bool nextLocked = !isItemLocked(trimmed);
    if (m_customStore) {
        m_customStore->setLocked(trimmed, nextLocked);
        return;
    }

    for (int i = 0; i < m_ephemeralItems.size(); ++i) {
        if (m_ephemeralItems.at(i).id == trimmed) {
            m_ephemeralItems[i].locked = nextLocked;
            applySnapshot();
            return;
        }
    }
    if (nextLocked)
        m_ephemeralLocks.insert(trimmed);
    else
        m_ephemeralLocks.remove(trimmed);
    applySnapshot();
}

bool PackViewModel::isItemLocked(const QString &itemId) const
{
    const QString trimmed = itemId.trimmed();
    if (trimmed.isEmpty())
        return false;
    if (m_customStore)
        return m_customStore->isLocked(trimmed);
    for (const CustomPackItem &item : m_ephemeralItems) {
        if (item.id == trimmed)
            return item.locked;
    }
    return m_ephemeralLocks.contains(trimmed);
}

QString PackViewModel::detectProhibitedWarning(const QString &name)
{
    const QString lower = name.trimmed().toLower();
    if (lower.isEmpty())
        return {};

    if (lower.contains(QLatin1String("steamer"))) {
        return QStringLiteral("Prohibited onboard (NCL rule) - garment steamers are a cabin fire hazard.");
    }
    if (lower.contains(QLatin1String("surge"))
        || lower.contains(QLatin1String("power strip"))
        || lower.contains(QLatin1String("extension cord"))) {
        return QStringLiteral("Prohibited onboard (NCL rule) - surge-protected power strips trip ship circuits; pack a non-surge USB hub.");
    }
    if (lower.contains(QLatin1String("candle")) || lower.contains(QLatin1String("incense"))) {
        return QStringLiteral("Prohibited onboard (NCL rule) - candles and incense open flames are banned.");
    }
    if (lower.contains(QLatin1String("drone")) || lower.contains(QLatin1String("quadcopter"))) {
        return QStringLiteral("Prohibited onboard (NCL rule) - drones are prohibited on ship decks and pier zones.");
    }
    if (lower.contains(QLatin1String("heating pad"))
        || lower.contains(QLatin1String("electric blanket"))
        || lower.contains(QLatin1String("hot plate"))
        || lower.contains(QLatin1String("immersion heater"))) {
        return QStringLiteral("Prohibited onboard (NCL rule) - heating pads and electric blankets are banned fire hazards.");
    }
    if (lower.contains(QLatin1String("clothes iron"))
        || lower.contains(QLatin1String("travel iron"))
        || lower.contains(QLatin1String("steam iron"))
        || lower.contains(QLatin1String("pressing iron"))) {
        return QStringLiteral("Prohibited onboard (NCL rule) - clothes irons are prohibited; request cabin pressing service.");
    }

    const bool hairTool = lower.contains(QLatin1String("curling"))
        || lower.contains(QLatin1String("flat iron"))
        || lower.contains(QLatin1String("hair"))
        || lower.contains(QLatin1String("supplement"))
        || lower.contains(QLatin1String("vitamin"));
    if (!hairTool) {
        QString cleaned = lower;
        for (int i = 0; i < cleaned.size(); ++i) {
            if (!cleaned.at(i).isLetterOrNumber())
                cleaned[i] = QLatin1Char(' ');
        }
        const QStringList tokens = cleaned.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (tokens.contains(QStringLiteral("iron")) || tokens.contains(QStringLiteral("irons"))) {
            return QStringLiteral("Prohibited onboard (NCL rule) - clothes irons are prohibited; request cabin pressing service.");
        }
    }
    return {};
}

bool PackViewModel::checkProhibitedItem(const QString &name)
{
    const QString warning = detectProhibitedWarning(name);
    if (m_prohibitedWarningLine != warning) {
        m_prohibitedWarningLine = warning;
        emit prohibitedWarningChanged();
    }
    return !warning.isEmpty();
}

void PackViewModel::generateOfflinePlan()
{
    if (m_customStore) {
        m_customStore->removeUnlockedGeneratedForTrip(m_activeTripId);
    } else {
        m_ephemeralItems.erase(std::remove_if(m_ephemeralItems.begin(), m_ephemeralItems.end(),
                                              [this](const CustomPackItem &i) {
                                                  return i.tripId == m_activeTripId && i.generated && !i.locked;
                                              }),
                               m_ephemeralItems.end());
    }

    QSet<QString> preservedNames;
    const QVector<CustomPackItem> existing = m_customStore
        ? m_customStore->forTrip(m_activeTripId)
        : m_ephemeralItems;
    QString firstProhibitedWarning;
    for (const CustomPackItem &item : existing) {
        if (item.tripId != m_activeTripId)
            continue;
        preservedNames.insert(item.name.trimmed().toLower());
        if (firstProhibitedWarning.isEmpty())
            firstProhibitedWarning = detectProhibitedWarning(item.name);
    }
    for (const PackLineView &row : m_lines.rows())
        preservedNames.insert(row.name.trimmed().toLower());

    const QVector<DayRow> days = m_trips ? m_trips->days() : QVector<DayRow>{};
    const QVector<Occasion> occasions = m_trips ? m_trips->occasions() : QVector<Occasion>{};
    const int tripDays = days.isEmpty() ? 5 : static_cast<int>(days.size());

    bool needRainShell = false;
    bool needWarmLayer = false;
    bool needWarmSunGear = false;
    bool hasSailOrSea = false;
    int eveningOccasions = 0;

    PortClimateAdvisoryService *climateSvc = PortClimateAdvisoryService::create(nullptr, nullptr);
    for (const DayRow &day : days) {
        if (day.kind == QLatin1String("sea") || day.kind == QLatin1String("embark"))
            hasSailOrSea = true;
        const QString port = day.portName.trimmed();
        if (port.isEmpty())
            continue;
        const PortClimate c = climateSvc->climateForPort(port);
        if (c.rainProbabilityPct >= 45)
            needRainShell = true;
        if (c.windSpeedKmh > 20 || c.tempMinC <= 14)
            needWarmLayer = true;
        if (c.tempMaxC >= 20)
            needWarmSunGear = true;
    }

    for (const Occasion &occ : occasions) {
        const QString text = (occ.name + QLatin1Char(' ') + occ.kind + QLatin1Char(' ') + occ.note).toLower();
        if (text.contains(QLatin1String("dinner"))
            || text.contains(QLatin1String("formal"))
            || text.contains(QLatin1String("evening"))
            || text.contains(QLatin1String("gala"))
            || text.contains(QLatin1String("dress"))) {
            ++eveningOccasions;
        }
    }
    if (eveningOccasions == 0 && (hasSailOrSea || tripDays >= 5))
        eveningOccasions = qMax(1, tripDays / 3);

    struct Candidate {
        QString name;
        QString category;
        double weightKg;
        int covers;
        QString reason;
    };

    const int topCount = qBound(2, (tripDays + 1) / 2, 7);
    const int bottomCount = qBound(2, (tripDays + 2) / 3, 4);

    QVector<Candidate> candidates = {
        {QStringLiteral("Passport & Boarding Docs"), QStringLiteral("essential"), 0.20, 1,
         QStringLiteral("Required at pier check-in and port border controls.")},
        {QStringLiteral("Daily Medications (+3d margin)"), QStringLiteral("health"), 0.30, tripDays + 3,
         QStringLiteral("Carry in hand luggage with three extra delay days.")},
        {QStringLiteral("Non-Surge USB Charger"), QStringLiteral("electronics"), 0.25, tripDays,
         QStringLiteral("Cruise-safe cabin power block without surge protection.")},
        {QStringLiteral("Walking Shoes"), QStringLiteral("shoes"), 0.90, tripDays,
         QStringLiteral("Broken-in footwear for shore excursions and decks.")},
        {QStringLiteral("Daypack"), QStringLiteral("essential"), 0.50, qMax(1, static_cast<int>(days.size())),
         QStringLiteral("Shore carry bag for water, layers, and port documents.")},
        {QStringLiteral("Daytime Tops x%1").arg(topCount), QStringLiteral("tops"), 0.22 * topCount, topCount,
         QStringLiteral("Breathable daily rotation sized to itinerary length.")},
        {QStringLiteral("Travel Bottoms x%1").arg(bottomCount), QStringLiteral("bottoms"), 0.42 * bottomCount, tripDays,
         QStringLiteral("Mix-and-match trousers or shorts across port days.")}
    };

    if (needRainShell) {
        candidates.append({QStringLiteral("Packable Rain Shell"), QStringLiteral("outerwear"), 0.40, 2,
                           QStringLiteral("Port climate shows elevated rain risk ashore.")});
    }
    if (needWarmLayer) {
        candidates.append({QStringLiteral("Windproof Mid-Layer"), QStringLiteral("outerwear"), 0.55, 3,
                           QStringLiteral("Warmth for breezy decks and cooler port mornings.")});
    }
    if (needWarmSunGear) {
        candidates.append({QStringLiteral("Sun Hat & Reef Sunscreen"), QStringLiteral("essential"), 0.30, 3,
                           QStringLiteral("UV protection for warm ports and open upper decks.")});
    }
    if (eveningOccasions > 0) {
        candidates.append({QStringLiteral("Smart Evening Outfit"), QStringLiteral("formal"), 0.80, eveningOccasions,
                           QStringLiteral("Covers evening dining and dress-up nights onboard.")});
    }

    for (const Candidate &c : candidates) {
        if (!detectProhibitedWarning(c.name).isEmpty())
            continue;
        if (preservedNames.contains(c.name.toLower()))
            continue;

        CustomPackItem item;
        item.id = newPbRecordId();
        item.tripId = m_activeTripId;
        item.name = c.name;
        item.category = c.category;
        item.packed = false;
        item.locked = false;
        item.generated = true;
        item.weightKg = c.weightKg;
        item.coverCount = c.covers;
        item.reason = c.reason;

        if (m_customStore)
            m_customStore->saveItem(item);
        else
            m_ephemeralItems.append(item);
    }

    if (m_prohibitedWarningLine != firstProhibitedWarning) {
        m_prohibitedWarningLine = firstProhibitedWarning;
        emit prohibitedWarningChanged();
    }

    if (!m_customStore)
        applySnapshot();
}

double PackViewModel::totalEstimatedWeightKg() const
{
    double total = 0.0;
    for (const PackLineView &row : m_lines.rows()) {
        total += TripPlanner::LuggageBalanceCalculator::estimateItemWeightKg(
            row.category, row.weightKg);
    }
    return total;
}

void PackViewModel::publishLuggageEstimate() const
{
    double checkedKg = 0.0;
    double carryOnKg = 0.0;
    for (const PackLineView &row : m_lines.rows()) {
        const double w = TripPlanner::LuggageBalanceCalculator::estimateItemWeightKg(
            row.category, row.weightKg);
        if (TripPlanner::LuggageBalanceCalculator::isCarryOnCategory(row.category))
            carryOnKg += w;
        else
            checkedKg += w;
    }
    TripPlanner::LuggageBalanceCalculator::create(nullptr, nullptr)
        ->recordPackEstimateKg(checkedKg, carryOnKg);
}

void PackViewModel::toggleLeave()
{
    setLeaveOpen(!m_leaveOpen);
}

void PackViewModel::openWhy(const QString &lead, const QString &rest)
{
    if (m_whyLead == lead && m_whyRest == rest)
        return;
    m_whyLead = lead;
    m_whyRest = rest;
    emit whyChanged();
}

void PackViewModel::closeWhy()
{
    if (m_whyLead.isEmpty() && m_whyRest.isEmpty())
        return;
    m_whyLead.clear();
    m_whyRest.clear();
    emit whyChanged();
}

void PackViewModel::switchTraveler()
{
    if (!m_trips || !m_hasOtherTraveler)
        return;
    const QJsonArray plans = m_trips->packingPlans();
    const QString current = m_trips->packingTravelerId();
    for (const QJsonValue &value : plans) {
        const QString id = travelerIdOf(value.toObject());
        if (id != current && !id.isEmpty()) {
            m_trips->setPackingTravelerId(id);
            return;
        }
    }
}

void PackViewModel::applySnapshot()
{
    if (!m_trips) {
        m_canEdit = false;
        m_writeMessage.clear();
        m_packState = QStringLiteral("idle");
        paintPlans({}, {});
        emit canEditChanged();
        emit writeMessageChanged();
        emit packStateChanged();
        return;
    }
    m_canEdit = m_trips->canEditChecklist();
    m_writeMessage = m_trips->packingWriteMessage();
    m_packState = m_trips->packState();
    paintPlans(m_trips->packingPlans(), m_trips->packingItemStates());
    emit canEditChanged();
    emit writeMessageChanged();
    emit packStateChanged();
}

void PackViewModel::paintPlans(const QJsonArray &plans, const QJsonObject &states)
{
    const QString travelerId = m_trips ? m_trips->packingTravelerId() : QString();
    PackRows rows = PackRowsBuilder::build(plans, states, travelerId);

    for (PackLineView &serverLine : rows.lines)
        serverLine.locked = isItemLocked(serverLine.itemId);

    QVector<CustomPackItem> custom = m_customStore
        ? m_customStore->forTrip(m_activeTripId)
        : QVector<CustomPackItem>{};
    if (!m_customStore) {
        for (const CustomPackItem &ep : m_ephemeralItems) {
            if (ep.tripId == m_activeTripId)
                custom.append(ep);
        }
    }

    bool hasGeneratedOffline = false;
    for (const CustomPackItem &item : custom) {
        hasGeneratedOffline = hasGeneratedOffline || item.generated;
        PackLineView line;
        line.itemId = item.id;
        line.name = item.name;
        line.category = item.category;
        line.packed = item.packed;
        line.worn = false;
        line.locked = item.locked;
        line.isCustom = true;
        line.coverCount = qMax(1, item.coverCount);
        line.weightKg = TripPlanner::LuggageBalanceCalculator::estimateItemWeightKg(
            item.category, item.weightKg);
        line.reason = item.reason.trimmed();
        const auto why = Formats::splitReason(line.reason);
        line.whyLead = why.first;
        line.whyRest = why.second;
        rows.lines.append(line);
    }

    if (!custom.isEmpty()) {
        std::sort(rows.lines.begin(), rows.lines.end(),
                  [](const PackLineView &a, const PackLineView &b) {
                      if (a.category != b.category)
                          return a.category < b.category;
                      if (a.name != b.name)
                          return a.name < b.name;
                      return a.itemId < b.itemId;
                  });
    }

    if (rows.leave.isEmpty() && hasGeneratedOffline) {
        const auto addOfflineLeave = [&rows](const QString &name, const QString &reason) {
            PackLeaveView lv;
            lv.name = name;
            lv.reason = reason;
            const auto why = Formats::splitReason(reason);
            lv.whyLead = why.first;
            lv.whyRest = why.second;
            rows.leave.append(lv);
        };
        addOfflineLeave(QStringLiteral("Garment Steamer & Clothes Iron"),
                        QStringLiteral("Prohibited onboard by NCL fire safety rules."));
        addOfflineLeave(QStringLiteral("Surge-Protected Power Strip"),
                        QStringLiteral("Prohibited onboard; bring a non-surge USB charger."));
    }

    m_travelerLabel = rows.travelerLabel;
    m_hasOtherTraveler = rows.hasOtherTraveler;
    m_emptyKind = rows.emptyKind;
    m_lines.setRows(rows.lines);
    m_leave.setRows(rows.leave);
    m_gaps.setRows(rows.gaps);
    publishLuggageEstimate();
    emit linesChanged();
    emit leaveChanged();
    emit gapsChanged();
    emit travelerChanged();
}
