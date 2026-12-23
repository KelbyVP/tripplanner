#include "plan/PlanMapListModel.h"

PlanMapListModel::PlanMapListModel(const QByteArrayList &roleList, QObject *parent)
    : QAbstractListModel(parent)
{
    int nextRole = Qt::UserRole + 1;
    for (const QByteArray &name : roleList) {
        m_roleNames.insert(nextRole, name);
        m_roleKeys.insert(nextRole, QString::fromUtf8(name));
        ++nextRole;
    }
}

void PlanMapListModel::setRows(const QVector<QVariantMap> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int PlanMapListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_rows.size();
}

QVariant PlanMapListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const auto keyIt = m_roleKeys.constFind(role);
    if (keyIt == m_roleKeys.constEnd())
        return {};
    return m_rows.at(index.row()).value(*keyIt);
}

QHash<int, QByteArray> PlanMapListModel::roleNames() const
{
    return m_roleNames;
}
