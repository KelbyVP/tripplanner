#include "PackViewModel.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QPair>

#include <algorithm>

namespace {

PackViewModel::CreateAttach g_createAttach = nullptr;

QPair<QString, QString> splitReason(const QString &reason)
{
    const QStringList parts =
        reason.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return {};
    QStringList lead;
    QStringList rest;
    for (int i = 0; i < parts.size(); ++i) {
        if (i < 12)
            lead.append(parts.at(i));
        else
            rest.append(parts.at(i));
    }
    return {lead.join(QLatin1Char(' ')), rest.join(QLatin1Char(' '))};
}

QString displayNameOf(const QJsonObject &plan)
{
    const QJsonObject traveler = plan.value(QStringLiteral("traveler")).toObject();
    const QJsonObject expand = traveler.value(QStringLiteral("expand")).toObject();
    QString name = expand.value(QStringLiteral("user")).toObject()
                       .value(QStringLiteral("display_name")).toString().trimmed();
    if (name.isEmpty())
        name = traveler.value(QStringLiteral("user")).toObject()
                   .value(QStringLiteral("display_name")).toString().trimmed();
    return name;
}

QString travelerIdOf(const QJsonObject &plan)
{
    const QJsonValue traveler = plan.value(QStringLiteral("traveler"));
    if (traveler.isString())
        return traveler.toString();
    if (traveler.isObject())
        return traveler.toObject().value(QStringLiteral("id")).toString();
    return {};
}

QJsonObject selectedPlan(const QJsonArray &plans, const QString &travelerId)
{
    for (const QJsonValue &value : plans) {
        const QJsonObject plan = value.toObject();
        if (travelerIdOf(plan) == travelerId && !travelerId.isEmpty())
            return plan;
    }
    if (plans.isEmpty())
        return {};
    return plans.at(0).toObject();
}

} // namespace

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
    // destructor delete it and leave this static dangling for the next
    // engine's singleton lookup.
    Q_UNUSED(engine)
    static PackViewModel *instance = nullptr;
    if (!instance) {
        instance = new PackViewModel(nullptr);
        if (g_createAttach)
            g_createAttach(instance);
    }
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

void PackViewModel::setCreateAttach(CreateAttach fn)
{
    g_createAttach = fn;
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
    return m_canEdit;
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
    if (!m_trips || !m_canEdit)
        return;
    m_trips->setPacked(itemId, packed);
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
        paintPlans({}, {});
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
    const QJsonObject plan = selectedPlan(plans, travelerId);
    m_travelerLabel = displayNameOf(plan);
    m_hasOtherTraveler = plans.size() > 1;

    QVector<PackLineView> lines;
    const QJsonArray rawLines = plan.value(QStringLiteral("lines")).toArray();
    for (const QJsonValue &value : rawLines) {
        const QJsonObject line = value.toObject();
        const QString decision = line.value(QStringLiteral("decision")).toString();
        if (!decision.isEmpty() && decision != QLatin1String("include"))
            continue;
        PackLineView row;
        row.itemId = line.value(QStringLiteral("item_id")).toString();
        row.name = line.value(QStringLiteral("name")).toString();
        row.category = line.value(QStringLiteral("category")).toString();
        const QString state = states.value(row.itemId).toString();
        row.worn = state == QLatin1String("worn");
        row.packed = row.worn || state == QLatin1String("packed");
        row.coverCount = line.value(QStringLiteral("covers_occasion_ids")).toArray().size();
        row.reason = line.value(QStringLiteral("reason")).toString().trimmed();
        const auto why = splitReason(row.reason);
        row.whyLead = why.first;
        row.whyRest = why.second;
        lines.append(row);
    }
    std::sort(lines.begin(), lines.end(), [](const PackLineView &a, const PackLineView &b) {
        if (a.category != b.category)
            return a.category < b.category;
        if (a.name != b.name)
            return a.name < b.name;
        return a.itemId < b.itemId;
    });

    QVector<PackLeaveView> leave;
    const QJsonArray rawLeave = plan.value(QStringLiteral("leave_out")).toArray();
    for (const QJsonValue &value : rawLeave) {
        const QJsonObject row = value.toObject();
        PackLeaveView out;
        out.name = row.value(QStringLiteral("name")).toString();
        out.reason = row.value(QStringLiteral("reason")).toString().trimmed();
        const auto why = splitReason(out.reason);
        out.whyLead = why.first;
        out.whyRest = why.second;
        leave.append(out);
    }

    QVector<PackGapView> gaps;
    const QJsonArray rawGaps = plan.value(QStringLiteral("gaps")).toArray();
    for (const QJsonValue &value : rawGaps) {
        PackGapView gap;
        gap.reason = value.toObject().value(QStringLiteral("reason")).toString().trimmed();
        const auto why = splitReason(gap.reason);
        gap.whyLead = why.first;
        gap.whyRest = why.second;
        gaps.append(gap);
    }

    if (plans.isEmpty())
        m_emptyKind = QStringLiteral("plan");
    else if (lines.isEmpty() && gaps.isEmpty())
        m_emptyKind = QStringLiteral("items");
    else
        m_emptyKind.clear();

    m_lines.setRows(lines);
    m_leave.setRows(leave);
    m_gaps.setRows(gaps);
    emit linesChanged();
    emit leaveChanged();
    emit gapsChanged();
    emit travelerChanged();
}
