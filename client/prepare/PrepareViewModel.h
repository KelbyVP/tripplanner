#pragma once

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QVector>

#include "ITripRepository.h"

struct EntryRequirement {
    QString country;
    QString requirementType; // "Passport", "Visa/ETA", "Declaration"
    QString status;          // "valid", "action_needed", "exempt"
    QString chip;            // Brief 22 K9. The 2-word at-rest condition.
    QDate deadlineDate;
    QString details;
};

class RequirementListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        CountryRole = Qt::UserRole + 1,
        RequirementTypeRole,
        StatusRole,
        ChipRole,
        DeadlineDateRole,
        DetailsRole
    };

    explicit RequirementListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setRequirements(const QVector<EntryRequirement> &reqs);

private:
    QVector<EntryRequirement> m_reqs;
};

/// Brief 22 K6. The port call sequence the climate rail paints, read off the
/// repository the way every other screen reads it: C++ filters and orders,
/// QML paints. Port and disembark days, deduplicated, in itinerary order.
class PortListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        PortNameRole = Qt::UserRole + 1,
        CountryRole
    };

    explicit PortListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setPorts(const QStringList &names, const QStringList &countries);

private:
    QStringList m_names;
    QStringList m_countries;
};

namespace TripPlanner {
class LuggageBalanceCalculator;
}
class PortClimateAdvisoryService;

class PrepareViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Prepare)
    QML_SINGLETON

    Q_PROPERTY(RequirementListModel* requirementModel READ requirementModel CONSTANT)
    Q_PROPERTY(PortListModel* portModel READ portModel CONSTANT)
    Q_PROPERTY(bool isEmpty READ isEmpty NOTIFY requirementsChanged)
    Q_PROPERTY(QString emptyLine READ emptyLine CONSTANT)
    Q_PROPERTY(bool metric READ metric WRITE setMetric NOTIFY readoutChanged)
    Q_PROPERTY(QString checkedWeightLine READ checkedWeightLine NOTIFY readoutChanged)
    Q_PROPERTY(QString carryOnWeightLine READ carryOnWeightLine NOTIFY readoutChanged)
    Q_PROPERTY(double luggageRatio READ luggageRatio NOTIFY readoutChanged)
    Q_PROPERTY(double carryOnLuggageRatio READ carryOnLuggageRatio NOTIFY readoutChanged)
    Q_PROPERTY(bool checkedNearLimit READ checkedNearLimit NOTIFY readoutChanged)
    Q_PROPERTY(bool carryOnNearLimit READ carryOnNearLimit NOTIFY readoutChanged)
    Q_PROPERTY(QString luggageWhyLine READ luggageWhyLine NOTIFY readoutChanged)

public:
    explicit PrepareViewModel(QObject *parent = nullptr);
    explicit PrepareViewModel(ITripRepository *repository, QObject *parent = nullptr);

    static PrepareViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_repository; }

    RequirementListModel *requirementModel() const;
    PortListModel *portModel() const;
    bool isEmpty() const;
    QString emptyLine() const { return QStringLiteral("No entry requirements pending"); }
    bool metric() const { return m_metric; }
    void setMetric(bool metric);
    QString checkedWeightLine() const;
    QString carryOnWeightLine() const;
    double luggageRatio() const;
    double carryOnLuggageRatio() const;
    bool checkedNearLimit() const;
    bool carryOnNearLimit() const;
    QString luggageWhyLine() const;

    Q_INVOKABLE QString climateBadgeText(const QString &portName) const;
    Q_INVOKABLE QString climateTempLine(const QString &portName) const;
    Q_INVOKABLE QString climateAdvisoryText(const QString &portName) const;
    Q_INVOKABLE QStringList climateLayers(const QString &portName) const;

    Q_INVOKABLE void setPassportExpiry(const QDate &expiry);
    Q_INVOKABLE void setNationality(const QString &nationality);

public slots:
    void refresh();

signals:
    void requirementsChanged();
    void readoutChanged();

private:
    void evaluate();
    void ensureReadouts();
    QString formatWeight(double kg) const;
    static double clampedRatio(double weight, double limit);
    static bool nearLimit(double weight, double limit, bool over);

    ITripRepository *m_repository{nullptr};
    RequirementListModel *m_model{nullptr};
    PortListModel *m_ports{nullptr};
    QDate m_passportExpiry;
    QString m_nationality;
    bool m_metric{true};
    TripPlanner::LuggageBalanceCalculator *m_luggage{nullptr};
    PortClimateAdvisoryService *m_climate{nullptr};
};
