#pragma once

#include "ITripRepository.h"

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVector>

struct UpcomingPortView {
    QString portTitle;
    QDate date;
    QString vehicleName;
};

class UpcomingPortModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        PortTitleRole = Qt::UserRole + 1,
        DateRole,
        VehicleNameRole
    };

    explicit UpcomingPortModel(QObject *parent = nullptr);

    void setRows(const QVector<UpcomingPortView> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<UpcomingPortView> m_rows;
};

class PlanViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Plan)
    QML_SINGLETON

    Q_PROPERTY(int totalDays READ totalDays NOTIFY dataChanged)
    Q_PROPERTY(int seaDaysCount READ seaDaysCount NOTIFY dataChanged)
    Q_PROPERTY(int portDaysCount READ portDaysCount NOTIFY dataChanged)
    Q_PROPERTY(int currentDayNumber READ currentDayNumber NOTIFY dataChanged)
    Q_PROPERTY(int portsVisited READ portsVisited NOTIFY dataChanged)
    Q_PROPERTY(QAbstractItemModel *upcomingPorts READ upcomingPorts NOTIFY dataChanged)

public:
    explicit PlanViewModel(QObject *parent = nullptr);

    static PlanViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    using CreateAttach = void (*)(PlanViewModel *);
    static void setCreateAttach(CreateAttach fn);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_trips; }

    int totalDays() const { return m_totalDays; }
    int seaDaysCount() const { return m_seaDays; }
    int portDaysCount() const { return m_portDays; }
    int currentDayNumber() const { return m_currentDayNumber; }
    int portsVisited() const { return m_portsVisited; }
    QAbstractItemModel *upcomingPorts() const;

    Q_INVOKABLE void refresh();

signals:
    void dataChanged();

private:
    void applySnapshot();

    ITripRepository *m_trips{nullptr};
    UpcomingPortModel m_upcomingPorts;

    int m_totalDays{0};
    int m_seaDays{0};
    int m_portDays{0};
    int m_currentDayNumber{0};
    int m_portsVisited{0};
};
