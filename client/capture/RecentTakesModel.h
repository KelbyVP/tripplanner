#pragma once

#include "media/CaptureRecord.h"

#include <QAbstractListModel>
#include <QHash>
#include <QVector>

/// Reverse-chronological visible capture rows for CaptureScreen.
class RecentTakesModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        KindRole = Qt::UserRole + 1,
        PathRole,
        WallAtRole,
        IdRole,
        DayDateRole
    };

    explicit RecentTakesModel(QObject *parent = nullptr);

    void setRows(const QVector<CaptureRecord> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<CaptureRecord> m_rows;
};

using CaptureRecentModel = RecentTakesModel;
