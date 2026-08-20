#include "LeaveByViewModel.h"
#include "FixtureRepository.h"
#include "ITripRepository.h"
#include "SkinController.h"
#include "TripData.h"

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
    auto *repo = FixtureRepository::instance();
    viewModel->setRepository(repo, repo->repoSignals());
    return viewModel;
}

void LeaveByViewModel::setRepository(ITripRepository *repo, TripRepositorySignals *repoSignals)
{
    if (m_repo == repo && m_repoSignals == repoSignals)
        return;
    if (m_repoSignals)
        QObject::disconnect(m_repoSignals, nullptr, this, nullptr);
    m_repo = repo;
    m_repoSignals = repoSignals;
    if (m_repoSignals)
        QObject::connect(m_repoSignals, &TripRepositorySignals::changed,
                         this, &LeaveByViewModel::notifyAll);
    notifyAll();
}

void LeaveByViewModel::refreshGroupRows()
{
    QVector<GroupRowView> rows;
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (day) {
        const SkinTokens &tokens = SkinController::instance()->tokens();
        for (const GroupRow &row : day->groupRows) {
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
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    return day ? day->leaveBy : QString();
}

bool LeaveByViewModel::hasLeaveBy() const
{
    return !leaveBy().isEmpty();
}

QString LeaveByViewModel::leaveByMeta() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day)
        return QString();
    return QStringLiteral("All aboard %1 · %2")
        .arg(day->allAboard, day->travelMeta);
}

QString LeaveByViewModel::clockLine() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day)
        return QString();
    const QString clock = day->clockLabel;
    const QString segment = day->segmentTimeLabel;
    if (clock.isEmpty())
        return segment;
    if (segment.isEmpty())
        return clock;
    return clock + QLatin1Char(' ') + segment;
}

QString LeaveByViewModel::locationTitle() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    return day ? day->locationTitle : QString();
}

QString LeaveByViewModel::locationMeta() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    return day ? day->locationMeta : QString();
}

QString LeaveByViewModel::slackLine() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    return day ? day->slackLine : QString();
}

QString LeaveByViewModel::positionLabel() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    return day ? day->positionLabel : QString();
}

QString LeaveByViewModel::groupTitle() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    return day ? day->groupTitle : QString();
}

double LeaveByViewModel::journeyProgress() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day)
        return 0.0;
    return qBound(0.0, day->journeyProgress, 1.0);
}

QAbstractItemModel *LeaveByViewModel::groupRows() const
{
    return const_cast<GroupRowModel *>(&m_groupRows);
}

QString LeaveByViewModel::fixtureBanner() const
{
    if (!m_repo)
        return QString();
    if (const DayRow *day = m_repo->visibleDay())
        return day->label;
    return m_repo->snapshot().header.label;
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
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    const int base = day ? day->slackMinutes : 0;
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
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    const int base = day ? day->slackMinutes : 0;
    setDemoOffsetMinutes(base - target);
}
