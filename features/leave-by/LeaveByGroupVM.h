#pragma once

#include "GroupFeed.h"

#include <QAbstractListModel>
#include <QColor>
#include <QDateTime>
#include <QString>
#include <QVector>

class ITripRepository;

/// One Leave-by group row after the group view derives `behind`.
struct GroupRowView {
    QString line;
    bool behind{false};
    QColor dotColor;
};

/// Typed group list. `behind` is already derived.
class GroupRowModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        LineRole = Qt::UserRole + 1,
        BehindRole,
        DotColorRole
    };

    explicit GroupRowModel(QObject *parent = nullptr);

    void setRows(const QVector<GroupRowView> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<GroupRowView> m_rows;
};

/// YOUR GROUP. The feed, the self id, and the painted rows.
class LeaveByGroupVM : public QObject
{
    Q_OBJECT

public:
    explicit LeaveByGroupVM(QObject *parent = nullptr);

    QAbstractItemModel *model() const;
    bool hasRows() const;

    void setFeed(const GroupFeed &feed);
    void setSelfUserId(const QString &userId);
    void pull(ITripRepository *repo);
    void refresh(bool hasLeaveBy, bool configuredForServer, const QDateTime &nowUtc,
                 ITripRepository *repo);

private:
    GroupRowModel m_rows;
    /// K11's rung 1. A feed that was never handed over is not a feed that came
    /// back empty, so "was setFeed ever called" is its own fact.
    bool m_hasFeed{false};
    GroupFeed m_feed;
    QString m_selfUserId;
};
