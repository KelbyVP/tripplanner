#pragma once

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QString>
#include <QVector>

#include "ITripRepository.h"

struct EntryRequirement {
    QString country;
    QString requirementType; // "Passport", "Visa/ETA", "Declaration"
    QString status;          // "valid", "action_needed", "exempt"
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

class PrepareViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(RequirementListModel* requirementModel READ requirementModel CONSTANT)

public:
    explicit PrepareViewModel(ITripRepository *repository, QObject *parent = nullptr);

    RequirementListModel *requirementModel() const;

    Q_INVOKABLE void setPassportExpiry(const QDate &expiry);
    Q_INVOKABLE void setNationality(const QString &nationality);

public slots:
    void refresh();

private:
    void evaluate();

    ITripRepository *m_repository;
    RequirementListModel *m_model;
    QDate m_passportExpiry;
    QString m_nationality;
};
