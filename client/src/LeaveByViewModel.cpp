#include "LeaveByViewModel.h"
#include "FixtureBind.h"
#include "FixtureTrip.h"
#include "SkinController.h"

#include <QtGlobal>

GroupRowModel::GroupRowModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void GroupRowModel::setRows(const QVector<GroupRowView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int GroupRowModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant GroupRowModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.model() != this
        || index.row() < 0 || index.row() >= m_rows.size())
        return QVariant();
    const GroupRowView &row = m_rows.at(index.row());
    switch (role) {
    case LineRole:
        return row.line;
    case BehindRole:
        return row.behind;
    case DotColorRole:
        return row.dotColor;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> GroupRowModel::roleNames() const
{
    return {
        {LineRole, "line"},
        {BehindRole, "behind"},
        {DotColorRole, "dotColor"},
    };
}

LeaveByViewModel::LeaveByViewModel(QObject *parent)
    : QObject(parent)
    , m_groupRows(this)
{
    connect(SkinController::instance(), &SkinController::skinChanged, this, [this] {
        refreshGroupRows();
        emit borderColorChanged();
    });
}

LeaveByViewModel *LeaveByViewModel::create(QQmlEngine *, QJSEngine *)
{
    auto *viewModel = new LeaveByViewModel(nullptr);
    viewModel->setFixture(FixtureTrip::instance());
    return viewModel;
}

void LeaveByViewModel::setFixture(FixtureTrip *fixture)
{
    attachFixture(m_fixture, fixture, this, &LeaveByViewModel::notifyAll);
    notifyAll();
}

void LeaveByViewModel::refreshGroupRows()
{
    QVector<GroupRowView> rows;
    if (m_fixture) {
        const SkinTokens &tokens = SkinController::instance()->tokens();
        for (const GroupRow &row : m_fixture->data().groupRows) {
            const bool behind = row.dot == QLatin1String("warn")
                || row.dot == QLatin1String("alert");
            rows.push_back({row.line, behind, behind ? tokens.warn : tokens.navy});
        }
    }
    m_groupRows.setRows(rows);
}

void LeaveByViewModel::notifyAlertProperties()
{
    emit slackMinutesChanged();
    emit borderStateChanged();
    emit borderColorChanged();
}

void LeaveByViewModel::notifyAll()
{
    refreshGroupRows();
    emit fixtureChanged();
    notifyAlertProperties();
}

QString LeaveByViewModel::leaveBy() const
{
    return m_fixture ? m_fixture->data().leaveBy : QString();
}

bool LeaveByViewModel::hasLeaveBy() const
{
    return !leaveBy().isEmpty();
}

QString LeaveByViewModel::leaveByMeta() const
{
    if (!m_fixture)
        return QString();
    return QStringLiteral("All aboard %1 · %2")
        .arg(m_fixture->data().allAboard, m_fixture->data().travelMeta);
}

QString LeaveByViewModel::clockLine() const
{
    if (!m_fixture)
        return QString();
    const QString clock = m_fixture->data().clockLabel;
    const QString segment = m_fixture->data().segmentTimeLabel;
    if (clock.isEmpty())
        return segment;
    if (segment.isEmpty())
        return clock;
    return clock + QLatin1Char(' ') + segment;
}

QString LeaveByViewModel::locationTitle() const
{
    return m_fixture ? m_fixture->data().locationTitle : QString();
}

QString LeaveByViewModel::locationMeta() const
{
    return m_fixture ? m_fixture->data().locationMeta : QString();
}

QString LeaveByViewModel::slackLine() const
{
    return m_fixture ? m_fixture->data().slackLine : QString();
}

QString LeaveByViewModel::positionLabel() const
{
    return m_fixture ? m_fixture->data().positionLabel : QString();
}

QString LeaveByViewModel::groupTitle() const
{
    return m_fixture ? m_fixture->data().groupTitle : QString();
}

double LeaveByViewModel::journeyProgress() const
{
    if (!m_fixture)
        return 0.0;
    return qBound(0.0, m_fixture->data().journeyProgress, 1.0);
}

QAbstractItemModel *LeaveByViewModel::groupRows() const
{
    return const_cast<GroupRowModel *>(&m_groupRows);
}

QString LeaveByViewModel::fixtureBanner() const
{
    return m_fixture ? m_fixture->data().label : QString();
}

QString LeaveByViewModel::liveLine() const
{
    return QStringLiteral("Live · works without signal");
}

QString LeaveByViewModel::pageTitle() const
{
    return QStringLiteral("Time to start back");
}

QString LeaveByViewModel::leaveByLabel() const
{
    return QStringLiteral("LEAVE BY");
}

QString LeaveByViewModel::standbyTitle() const
{
    return QStringLiteral("Port agent · on standby");
}

QString LeaveByViewModel::standbyMeta() const
{
    return QStringLiteral("Shown if you fall behind");
}

QString LeaveByViewModel::backLabel() const
{
    return QStringLiteral("Back");
}

int LeaveByViewModel::slackMinutes() const
{
    return effectiveSlack();
}

int LeaveByViewModel::effectiveSlack() const
{
    const int base = m_fixture ? m_fixture->data().slackMinutes : 0;
    return base - m_demoOffsetMinutes;
}

QString LeaveByViewModel::borderState() const
{
    const int minutes = effectiveSlack();
    if (minutes < 0)
        return QStringLiteral("alert");
    if (minutes < 30)
        return QStringLiteral("warn");
    return QStringLiteral("ok");
}

QColor LeaveByViewModel::borderColor() const
{
    const SkinTokens &tokens = SkinController::instance()->tokens();
    const int minutes = effectiveSlack();
    if (minutes < 0)
        return tokens.alert;
    if (minutes < 30)
        return tokens.warn;
    return tokens.ok;
}

void LeaveByViewModel::setDemoOffsetMinutes(int minutes)
{
    if (m_demoOffsetMinutes == minutes)
        return;
    m_demoOffsetMinutes = minutes;
    emit demoOffsetMinutesChanged();
    notifyAlertProperties();
}

void LeaveByViewModel::setDemoState(const QString &state)
{
    int target = 0;
    if (state == QLatin1String("ok"))
        target = 30;
    else if (state == QLatin1String("warn"))
        target = 20;
    else if (state == QLatin1String("alert"))
        target = -1;
    else
        return;
    const int base = m_fixture ? m_fixture->data().slackMinutes : 0;
    setDemoOffsetMinutes(base - target);
}
