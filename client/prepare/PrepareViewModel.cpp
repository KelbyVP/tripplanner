#include "PrepareViewModel.h"
#include "TripRepositorySignals.h"

RequirementListModel::RequirementListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int RequirementListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_reqs.size();
}

QVariant RequirementListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_reqs.size())
        return QVariant();

    const auto &req = m_reqs.at(index.row());
    switch (role) {
    case CountryRole:
        return req.country;
    case RequirementTypeRole:
        return req.requirementType;
    case StatusRole:
        return req.status;
    case DeadlineDateRole:
        return req.deadlineDate;
    case DetailsRole:
        return req.details;
    }
    return QVariant();
}

QHash<int, QByteArray> RequirementListModel::roleNames() const
{
    return {
        {CountryRole, "country"},
        {RequirementTypeRole, "requirementType"},
        {StatusRole, "status"},
        {DeadlineDateRole, "deadlineDate"},
        {DetailsRole, "details"}
    };
}

void RequirementListModel::setRequirements(const QVector<EntryRequirement> &reqs)
{
    beginResetModel();
    m_reqs = reqs;
    endResetModel();
}

PrepareViewModel::PrepareViewModel(ITripRepository *repository, QObject *parent)
    : QObject(parent)
    , m_repository(repository)
    , m_model(new RequirementListModel(this))
    , m_nationality("US")
{
    if (m_repository) {
        connect(&m_repository->notifier(), &TripRepositorySignals::changed,
            this, &PrepareViewModel::refresh);
        refresh();
    }
}

RequirementListModel *PrepareViewModel::requirementModel() const
{
    return m_model;
}

void PrepareViewModel::setPassportExpiry(const QDate &expiry)
{
    m_passportExpiry = expiry;
    evaluate();
}

void PrepareViewModel::setNationality(const QString &nationality)
{
    m_nationality = nationality;
    evaluate();
}

void PrepareViewModel::refresh()
{
    evaluate();
}

void PrepareViewModel::evaluate()
{
    if (!m_repository)
        return;

    QVector<DayRow> days = m_repository->days();
    if (days.isEmpty()) {
        m_model->setRequirements({});
        return;
    }

    QDate tripStart;
    QDate tripEnd;
    QStringList visitedCountries;

    for (const auto &day : days) {
        if (tripStart.isNull() || day.date < tripStart)
            tripStart = day.date;
        if (tripEnd.isNull() || day.date > tripEnd)
            tripEnd = day.date;

        QString country = day.country.trimmed();
        if (!country.isEmpty() && !visitedCountries.contains(country) && country != "USA") {
            visitedCountries.append(country);
        }
    }

    QVector<EntryRequirement> reqs;

    // Passport validity check (6 months after trip end date)
    QDate requiredPassportExpiry = tripEnd.addMonths(6);
    QString passportStatus = "action_needed";
    if (m_passportExpiry.isValid() && m_passportExpiry >= requiredPassportExpiry) {
        passportStatus = "valid";
    }

    reqs.append({
        "Multiple",
        "Passport",
        passportStatus,
        tripStart,
        QString("Passport must be valid until %1 (6 months after trip end)").arg(requiredPassportExpiry.toString(Qt::ISODate))
    });

    // Visa/ETA requirements
    for (const QString &country : visitedCountries) {
        QString status = "action_needed";
        QString details = "";
        QString reqType = "Visa/ETA";
        
        if (country == "Canada") {
            if (m_nationality == "US") {
                status = "exempt";
                details = "US citizens are exempt from Canada eTA. Confirm on official IRCC pages.";
            } else {
                details = "Check Canada entry documents (eTA).";
            }
        } else if (country == "Portugal" || country == "Spain") {
            details = "Schengen area. Check 90/180 rule and ETIAS (if applicable).";
        } else if (country == "UK territory" || country == "Gibraltar") {
            details = "Gibraltar entry rules (not Schengen). Verify current rules.";
        } else {
            details = "Verify entry requirements.";
        }

        reqs.append({
            country,
            reqType,
            status,
            tripStart, // Approximation
            details
        });
    }

    m_model->setRequirements(reqs);
}
