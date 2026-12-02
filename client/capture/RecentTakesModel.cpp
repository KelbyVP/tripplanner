#include "capture/RecentTakesModel.h"

RecentTakesModel::RecentTakesModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void RecentTakesModel::setRows(const QVector<CaptureRecord> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int RecentTakesModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant RecentTakesModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.model() != this
        || index.row() < 0 || index.row() >= m_rows.size())
        return QVariant();
    const CaptureRecord &row = m_rows.at(index.row());
    switch (role) {
    case KindRole:
        return row.kind;
    case PathRole:
        return row.path;
    case WallAtRole:
        return row.wallAt;
    case IdRole:
        return row.id;
    case DayDateRole:
        return row.dayDate;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> RecentTakesModel::roleNames() const
{
    return {
        {KindRole, "kind"},
        {PathRole, "path"},
        {WallAtRole, "wallAt"},
        {IdRole, "id"},
        {DayDateRole, "dayDate"},
    };
}
