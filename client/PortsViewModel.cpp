#include "PortsViewModel.h"

#include "AshoreWindow.h"

#include <QLatin1Char>
#include <QLatin1String>
#include <QLocale>

#include <algorithm>

namespace {

PortsViewModel::CreateAttach g_createAttach = nullptr;

const QChar kMiddleDot(0x00B7);

bool rowIsAddressable(const QModelIndex &index, const QAbstractListModel *model,
                      int count)
{
    return index.isValid() && index.model() == model
        && index.row() >= 0 && index.row() < count;
}

bool isLandDay(const DayRow &d)
{
    if (!d.date.isValid())
        return false;
    if (d.portName.trimmed().isEmpty())
        return false;
    return d.kind == QLatin1String("port")
        || d.kind == QLatin1String("embark")
        || d.kind == QLatin1String("disembark");
}

QString formatDateLine(const DayRow &d)
{
    const QString day = QLocale::c().toString(d.date, QStringLiteral("d MMM"));
    const QString country = d.country.trimmed();
    if (country.isEmpty())
        return day;
    return day + QLatin1Char(' ') + kMiddleDot + QLatin1Char(' ') + country;
}

QString listStateOf(SyncState state, int landCount)
{
    switch (state) {
    case SyncState::Checking:
        return landCount > 0 ? QStringLiteral("ready") : QStringLiteral("empty");
    case SyncState::Ready:
        return landCount > 0 ? QStringLiteral("ready") : QStringLiteral("empty");
    case SyncState::Offline:
        return landCount > 0 ? QStringLiteral("offline") : QStringLiteral("empty");
    case SyncState::Failed:
        return landCount > 0 ? QStringLiteral("ready") : QStringLiteral("empty");
    case SyncState::Idle:
        return QStringLiteral("empty");
    }
    return QStringLiteral("empty");
}

} // namespace

PortRowModel::PortRowModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void PortRowModel::setRows(const QVector<PortRowView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int PortRowModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant PortRowModel::data(const QModelIndex &index, int role) const
{
    if (!rowIsAddressable(index, this, m_rows.size()))
        return QVariant();
    const PortRowView &row = m_rows.at(index.row());
    switch (role) {
    case NameRole:
        return row.name;
    case DateLineRole:
        return row.dateLine;
    case WindowRole:
        return row.window;
    case IsLiveRole:
        return row.isLive;
    case DateRole:
        return row.date;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> PortRowModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {DateLineRole, "dateLine"},
        {WindowRole, "window"},
        {IsLiveRole, "isLive"},
        {DateRole, "date"},
    };
}

void PortsViewModel::setCreateAttach(CreateAttach fn)
{
    g_createAttach = fn;
}

PortsViewModel::PortsViewModel(QObject *parent)
    : QObject(parent)
    , m_ports(this)
{
}

PortsViewModel *PortsViewModel::create(QQmlEngine *, QJSEngine *)
{
    // One instance for every engine, on C++ ownership, matching Pack and Memories. A fresh
    // model per engine re-attached itself to the shared session and left the engine free to
    // collect an object ArtworkSession still pointed at.
    static PortsViewModel *instance = nullptr;
    if (!instance) {
        instance = new PortsViewModel(nullptr);
        if (g_createAttach)
            g_createAttach(instance);
    }
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

void PortsViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_trips != repo) {
        if (m_trips)
            QObject::disconnect(&m_trips->notifier(), nullptr, this, nullptr);
        m_trips = repo;
        if (m_trips)
            QObject::connect(&m_trips->notifier(), &TripRepositorySignals::changed,
                             this, &PortsViewModel::applySnapshot);
    }
    applySnapshot();
}

void PortsViewModel::setRows(const QVector<DayRow> &rows)
{
    applyRows(rows);
}

QAbstractItemModel *PortsViewModel::ports() const
{
    return const_cast<PortRowModel *>(&m_ports);
}

bool PortsViewModel::isEmpty() const
{
    return m_rows.isEmpty();
}

QString PortsViewModel::emptyLine() const
{
    return QStringLiteral("No ports yet");
}

void PortsViewModel::refresh()
{
    applySnapshot();
    if (m_trips)
        m_trips->refresh();
}

void PortsViewModel::activateRow(int i)
{
    if (i < 0 || i >= m_rows.size())
        return;
    emit rowActivated(m_rows.at(i).date);
}

void PortsViewModel::applySnapshot()
{
    if (!m_trips || m_trips->source() == Source::Fixture
        || m_trips->state() == SyncState::Idle) {
        applyRows({});
        setListState(QStringLiteral("empty"));
        return;
    }
    applyRows(m_trips->days());
    setListState(listStateOf(m_trips->state(), m_rows.size()));
}

void PortsViewModel::applyRows(const QVector<DayRow> &rows)
{
    QVector<DayRow> land;
    land.reserve(rows.size());
    for (const DayRow &row : rows) {
        if (isLandDay(row))
            land.append(row);
    }
    std::sort(land.begin(), land.end(), [](const DayRow &a, const DayRow &b) {
        if (a.date != b.date)
            return a.date < b.date;
        return a.id < b.id;
    });

    const QDate live = liveDate();
    QVector<PortRowView> painted;
    painted.reserve(land.size());
    for (const DayRow &row : land) {
        PortRowView view;
        view.name = row.portName;
        view.dateLine = formatDateLine(row);
        view.window = AshoreWindow::format(row.gangwayOpenMin, row.allAboardMin);
        view.isLive = live.isValid() && live == row.date;
        view.date = row.date;
        painted.append(view);
    }

    const bool sameCount = painted.size() == m_rows.size();
    bool same = sameCount;
    if (same) {
        for (int i = 0; i < painted.size(); ++i) {
            const PortRowView &a = painted.at(i);
            const PortRowView &b = m_rows.at(i);
            if (a.name != b.name || a.dateLine != b.dateLine || a.window != b.window
                || a.isLive != b.isLive || a.date != b.date) {
                same = false;
                break;
            }
        }
    }
    if (same)
        return;

    m_rows = painted;
    m_ports.setRows(m_rows);
    if (!m_trips)
        setListState(m_rows.isEmpty() ? QStringLiteral("empty")
                                      : QStringLiteral("ready"));
    emit portsChanged();
}

void PortsViewModel::setListState(const QString &state)
{
    if (m_listState == state)
        return;
    m_listState = state;
    emit listStateChanged();
}

QDate PortsViewModel::liveDate() const
{
    if (!m_trips)
        return {};
    return m_trips->snapshot().visible.liveDate;
}
