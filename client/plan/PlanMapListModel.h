#pragma once

#include <QAbstractListModel>
#include <QByteArrayList>
#include <QHash>
#include <QString>
#include <QVariantMap>
#include <QVector>

class PlanMapListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    explicit PlanMapListModel(const QByteArrayList &roleList, QObject *parent = nullptr);

    void setRows(const QVector<QVariantMap> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QHash<int, QByteArray> m_roleNames;
    QHash<int, QString> m_roleKeys;
    QVector<QVariantMap> m_rows;
};
