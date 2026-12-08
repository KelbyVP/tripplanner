#include "PackViewModel.h"
#include "PackRowsBuilder.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "PackItemStore.h"
#include "RecordId.h"
#include "TravelerId.h"
#include "TripGateViewModel.h"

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
            {WhyRestRole, "whyRest"}};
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
    // One instance for every engine, on C++ ownership, matching Ports and
    // Memories. Parenting the instance to the first engine let that engine's
    // destructor delete it and leave the cached pointer dangling.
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
    return m_customStore != nullptr && !m_customStore->forTrip(m_activeTripId).isEmpty();
}

QString PackViewModel::writeMessage() const
{
    return m_writeMessage;
}

QString PackViewModel::fixtureBanner() const
{
    return {};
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
    if (!m_trips || !m_canEdit)
        return;
    m_trips->setPacked(itemId, packed);
}

QString PackViewModel::addCustomItem(const QString &name, const QString &category)
{
    if (!m_customStore || name.trimmed().isEmpty())
        return {};
    CustomPackItem item;
    item.id = newPbRecordId();
    item.tripId = m_activeTripId;
    item.name = name.trimmed();
    item.category = category.trimmed().isEmpty() ? QStringLiteral("essential") : category.trimmed();
    item.packed = false;
    m_customStore->saveItem(item);
    return item.id;
}

void PackViewModel::removeCustomItem(const QString &itemId)
{
    if (!m_customStore || itemId.trimmed().isEmpty())
        return;
    m_customStore->removeItem(itemId.trimmed());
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
    if (m_customStore) {
        const QVector<CustomPackItem> custom = m_customStore->forTrip(m_activeTripId);
        for (const CustomPackItem &item : custom) {
            PackLineView line;
            line.itemId = item.id;
            line.name = item.name;
            line.category = item.category;
            line.packed = item.packed;
            line.worn = false;
            line.coverCount = 1;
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
    }
    m_travelerLabel = rows.travelerLabel;
    m_hasOtherTraveler = rows.hasOtherTraveler;
    m_emptyKind = rows.emptyKind;
    m_lines.setRows(rows.lines);
    m_leave.setRows(rows.leave);
    m_gaps.setRows(rows.gaps);
    emit linesChanged();
    emit leaveChanged();
    emit gapsChanged();
    emit travelerChanged();
}
