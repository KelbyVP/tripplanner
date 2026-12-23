#include "PortsViewModel.h"
#include "ui/Formats.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "AshoreWindow.h"

#include <QLatin1Char>
#include <QLatin1String>
#include <QLocale>

#include <algorithm>

namespace {


const QChar kMiddleDot(0x00B7);

QString currencyForCountry(const QString &country)
{
    const QString key = country.trimmed().toLower();
    if (key.isEmpty())
        return {};
    if (key == QLatin1String("usa") || key == QLatin1String("us")
        || key == QLatin1String("united states") || key == QLatin1String("puerto rico"))
        return QStringLiteral("USD");
    if (key == QLatin1String("canada"))
        return QStringLiteral("CAD");
    if (key == QLatin1String("gibraltar") || key == QLatin1String("uk")
        || key == QLatin1String("united kingdom") || key == QLatin1String("england")
        || key == QLatin1String("scotland"))
        return QStringLiteral("GBP");
    if (key == QLatin1String("portugal") || key == QLatin1String("spain")
        || key == QLatin1String("france") || key == QLatin1String("italy")
        || key == QLatin1String("greece") || key == QLatin1String("germany")
        || key == QLatin1String("netherlands") || key == QLatin1String("belgium")
        || key == QLatin1String("ireland") || key == QLatin1String("austria")
        || key == QLatin1String("finland") || key == QLatin1String("malta")
        || key == QLatin1String("croatia"))
        return QStringLiteral("EUR");
    if (key == QLatin1String("morocco"))
        return QStringLiteral("MAD");
    if (key == QLatin1String("norway"))
        return QStringLiteral("NOK");
    if (key == QLatin1String("denmark"))
        return QStringLiteral("DKK");
    if (key == QLatin1String("sweden"))
        return QStringLiteral("SEK");
    if (key == QLatin1String("iceland"))
        return QStringLiteral("ISK");
    if (key == QLatin1String("switzerland"))
        return QStringLiteral("CHF");
    if (key == QLatin1String("japan"))
        return QStringLiteral("JPY");
    if (key == QLatin1String("mexico"))
        return QStringLiteral("MXN");
    if (key == QLatin1String("australia"))
        return QStringLiteral("AUD");
    if (key == QLatin1String("new zealand"))
        return QStringLiteral("NZD");
    return {};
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
    if (!Formats::rowIsAddressable(index, this, m_rows.size()))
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
    case CountryRole:
        return row.country;
    case GangwayOpenMinRole:
        return row.gangwayOpenMin;
    case AllAboardMinRole:
        return row.allAboardMin;
    case CurrencyCodeRole:
        return row.currencyCode;
    case CurrencyTransitionLineRole:
        return row.currencyTransitionLine;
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
        {CountryRole, "country"},
        {GangwayOpenMinRole, "gangwayOpenMin"},
        {AllAboardMinRole, "allAboardMin"},
        {CurrencyCodeRole, "currencyCode"},
        {CurrencyTransitionLineRole, "currencyTransitionLine"},
    };
}

PortsViewModel::PortsViewModel(QObject *parent)
    : QObject(parent)
    , m_ports(this)
{
}

PortsViewModel *PortsViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<PortsViewModel>(engine, [] {
        auto *instance = new PortsViewModel(nullptr);
        SessionInstall::fire(instance);
        return instance;
    });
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

QString PortsViewModel::emergencyLabel() const
{
    return QStringLiteral("Emergency");
}

QString PortsViewModel::inTownLabel() const
{
    return QStringLiteral("In Town");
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

void PortsViewModel::openInTownRow(int i)
{
    if (i < 0 || i >= m_rows.size())
        return;
    const PortRowView &row = m_rows.at(i);
    const int allAboard = row.allAboardMin >= 0 ? row.allAboardMin : 1020;
    const int gangwayOpen = row.gangwayOpenMin >= 0 ? row.gangwayOpenMin : 480;
    emit inTownRequested(row.name, row.country, allAboard, gangwayOpen);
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
        if (Formats::isLandDay(row))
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
    QString lastCurrency;
    for (const DayRow &row : land) {
        PortRowView view;
        view.name = row.portName;
        view.country = row.country.trimmed();
        view.dateLine = formatDateLine(row);
        view.window = AshoreWindow::format(row.gangwayOpenMin, row.allAboardMin);
        view.isLive = live.isValid() && live == row.date;
        view.date = row.date;
        view.gangwayOpenMin = row.gangwayOpenMin.value_or(-1);
        view.allAboardMin = row.allAboardMin.value_or(-1);
        view.currencyCode = currencyForCountry(view.country);
        if (!lastCurrency.isEmpty() && !view.currencyCode.isEmpty()
            && view.currencyCode != lastCurrency) {
            view.currencyTransitionLine =
                lastCurrency + QStringLiteral(" → ") + view.currencyCode;
        }
        if (!view.currencyCode.isEmpty())
            lastCurrency = view.currencyCode;
        painted.append(view);
    }

    const bool sameCount = painted.size() == m_rows.size();
    bool same = sameCount;
    if (same) {
        for (int i = 0; i < painted.size(); ++i) {
            const PortRowView &a = painted.at(i);
            const PortRowView &b = m_rows.at(i);
            if (a.name != b.name || a.country != b.country || a.dateLine != b.dateLine
                || a.window != b.window || a.isLive != b.isLive || a.date != b.date
                || a.gangwayOpenMin != b.gangwayOpenMin || a.allAboardMin != b.allAboardMin
                || a.currencyCode != b.currencyCode
                || a.currencyTransitionLine != b.currencyTransitionLine) {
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
