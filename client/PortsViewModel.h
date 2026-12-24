#pragma once

#include "ITripRepository.h"

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVector>

/// One Ports row after C++ has filtered, sorted, and formatted it.
struct PortRowView {
    QString name;
    QString country;
    QString dateLine;
    QString window;
    bool isLive{false};
    QDate date;
    int gangwayOpenMin{-1};
    int allAboardMin{-1};
    QString currencyCode;
    QString currencyTransitionLine;
};

/// Typed land-day list owned by Ports. QML reads roles; it does not format.
class PortRowModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        NameRole = Qt::UserRole + 1,
        DateLineRole,
        WindowRole,
        IsLiveRole,
        DateRole,
        CountryRole,
        GangwayOpenMinRole,
        AllAboardMinRole,
        CurrencyCodeRole,
        CurrencyTransitionLineRole
    };

    explicit PortRowModel(QObject *parent = nullptr);

    void setRows(const QVector<PortRowView> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<PortRowView> m_rows;
};

/// Brief 16. Land-day list for the Ports tab. Painter only: the repository
/// owns the calendar, AshoreWindow owns the window sentence, and this class
/// filters, formats, and emits the tap. No network, no channel type, no
/// fixture read.
class PortsViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Ports)
    QML_SINGLETON

    Q_PROPERTY(QAbstractItemModel *ports READ ports NOTIFY portsChanged)
    Q_PROPERTY(bool isEmpty READ isEmpty NOTIFY portsChanged)
    Q_PROPERTY(QString emptyLine READ emptyLine CONSTANT)
    Q_PROPERTY(QString emergencyLabel READ emergencyLabel CONSTANT)
    Q_PROPERTY(QString inTownLabel READ inTownLabel CONSTANT)
    Q_PROPERTY(QString listState READ listState NOTIFY listStateChanged)

public:
    explicit PortsViewModel(QObject *parent);

    static PortsViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    /// Non-owning. The only data seam. Null leaves the empty plate.
    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_trips; }

    /// PR 2 test seam: inject domain rows without a repository.
    void setRows(const QVector<DayRow> &rows);

    QAbstractItemModel *ports() const;
    bool isEmpty() const;
    QString emptyLine() const;
    QString emergencyLabel() const;
    QString inTownLabel() const;
    QString listState() const { return m_listState; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void activateRow(int i);
    Q_INVOKABLE void openInTownRow(int i);

signals:
    void portsChanged();
    void listStateChanged();
    void rowActivated(const QDate &date);
    void inTownRequested(const QString &portName, const QString &country,
                         int allAboardMin, int gangwayOpenMin);

private:
    void applySnapshot();
    void applyRows(const QVector<DayRow> &rows);
    void setListState(const QString &state);
    QDate liveDate() const;

    ITripRepository *m_trips{nullptr};
    PortRowModel m_ports;
    QVector<PortRowView> m_rows;
    QString m_listState{QStringLiteral("empty")};
};
