#include "PlanViewModel.h"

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

namespace {
PlanViewModel::CreateAttach g_attach = nullptr;
}

PlanViewModel::PlanViewModel(QObject *parent)
    : QObject(parent)
    , m_upcomingPorts(this)
{
}

PlanViewModel *PlanViewModel::create(QQmlEngine *, QJSEngine *)
{
    PlanViewModel *vm = new PlanViewModel();
    if (g_attach)
        g_attach(vm);
    return vm;
}

void PlanViewModel::setCreateAttach(CreateAttach fn)
{
    g_attach = fn;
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

QAbstractItemModel *PlanViewModel::upcomingPorts() const
{
    // Need to cast away const for QML property.
    return const_cast<UpcomingPortModel *>(&m_upcomingPorts);
}

void PlanViewModel::refresh()
{
    if (m_trips)
        m_trips->refresh();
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
