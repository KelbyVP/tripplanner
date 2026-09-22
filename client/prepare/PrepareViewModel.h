#pragma once

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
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

class PrepareViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Prepare)
    QML_SINGLETON

    Q_PROPERTY(RequirementListModel* requirementModel READ requirementModel CONSTANT)
    Q_PROPERTY(PortListModel* portModel READ portModel CONSTANT)
    Q_PROPERTY(bool isEmpty READ isEmpty NOTIFY requirementsChanged)
    Q_PROPERTY(QString emptyLine READ emptyLine CONSTANT)

public:
    explicit PrepareViewModel(QObject *parent = nullptr);
    explicit PrepareViewModel(ITripRepository *repository, QObject *parent = nullptr);

    static PrepareViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    using CreateAttach = void (*)(PrepareViewModel *);
    static void setCreateAttach(CreateAttach fn);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_repository; }

    RequirementListModel *requirementModel() const;
    PortListModel *portModel() const;
    bool isEmpty() const;
    QString emptyLine() const { return QStringLiteral("No entry requirements pending"); }

    Q_INVOKABLE void setPassportExpiry(const QDate &expiry);
    Q_INVOKABLE void setNationality(const QString &nationality);

public slots:
    void refresh();

signals:
    void requirementsChanged();

private:
    void evaluate();

    ITripRepository *m_repository{nullptr};
    RequirementListModel *m_model{nullptr};
    PortListModel *m_ports{nullptr};
    QDate m_passportExpiry;
    QString m_nationality;
};
