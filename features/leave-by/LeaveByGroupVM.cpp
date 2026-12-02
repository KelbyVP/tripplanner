#include "LeaveByGroupVM.h"

#include <optional>

#include "GroupLine.h"
#include "ITripRepository.h"
#include "SemanticPalette.h"
#include "SkinSurface.h"
#include "ui/Formats.h"

LeaveByGroupVM::LeaveByGroupVM(QObject *parent)
    : QObject(parent)
    , m_rows(this)
{
}

QAbstractItemModel *LeaveByGroupVM::model() const
{
    return const_cast<GroupRowModel *>(&m_rows);
}

bool LeaveByGroupVM::hasRows() const
{
    return m_rows.rowCount() > 0;
}

void LeaveByGroupVM::setFeed(const GroupFeed &feed)
{
    m_hasFeed = true;
    m_feed = feed;
    // K13. Only whoever listed the feed knows which of these authors is the
    // person holding the phone, so the id rides in with the rows. An empty one
    // leaves whatever was set directly in place rather than un-naming the
    // reader on the first repaint.
    if (!feed.selfUserId.isEmpty())
        m_selfUserId = feed.selfUserId;
}

void LeaveByGroupVM::setSelfUserId(const QString &userId)
{
    m_selfUserId = userId;
}

void LeaveByGroupVM::pull(ITripRepository *repo)
{
    if (!repo)
        return;
    const std::optional<GroupFeed> feed = repo->groupFeed();
    if (!feed)
        return; // K11 rung 2: no channel is not the same as nobody has shared
    m_hasFeed = true;
    m_feed = *feed;
    if (!feed->selfUserId.isEmpty())
        m_selfUserId = feed->selfUserId;
}

void LeaveByGroupVM::refresh(bool hasLeaveBy, bool configuredForServer,
                             const QDateTime &nowUtc, ITripRepository *repo)
{
    // Brief 14 K11, top to bottom. Every rung is a reason to paint less, and
    // the fixture rows sit on the one rung where an authored name is honest.
    QVector<GroupRowView> rows;
    const SkinTokens &tokens = skinSurface()->tokens();
    const auto push = [&rows, &tokens](const QString &line, const QString &dot) {
        const bool behind = dot == QLatin1String("warn") || dot == QLatin1String("alert");
        rows.push_back({line, behind,
                        SemanticPalette::colorFor(
                            tokens, behind ? QStringLiteral("groupBehind")
                                           : QStringLiteral("groupWithParty"))});
    };

    // K19. No leave-by, no group. A card that ranked people against a deadline
    // the ship does not have that day would be ranking them against nothing.
    if (repo && hasLeaveBy) {
        if (m_hasFeed) {
            // K11, rungs 3 and 5. `listed` unknown is not `listed` false: a
            // channel that has not answered has said nothing, and nothing is
            // what the card says back.
            if (m_feed.listedKnown && m_feed.listed) {
                for (const GroupLineRow &row :
                     GroupLine::compose(m_feed.items, m_selfUserId, nowUtc))
                    push(row.line, row.dot);
            }
        } else if (!configuredForServer) {
            // K11, rung 2. An unconfigured build is a design fixture, and the
            // authored rows are what the look-lock plates are made of. Pointed
            // at a server it is not a mockup, so they do not stand in for
            // people who have not shared.
            for (const GroupRow &row : repo->snapshot().visible.groupRows)
                push(row.line, row.dot);
        }
    }
    m_rows.setRows(rows);
}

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
    if (!Formats::rowIsAddressable(index, this, m_rows.size()))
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
