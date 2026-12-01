#include "PrepareViewModel.h"

#include "EntryRulesEvaluator.h"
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
    case ChipRole:
        return req.chip;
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
        {ChipRole, "chip"},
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

PortListModel::PortListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int PortListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_names.size();
}

QVariant PortListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_names.size())
        return QVariant();
    switch (role) {
    case PortNameRole:
        return m_names.at(index.row());
    case CountryRole:
        return m_countries.at(index.row());
    }
    return QVariant();
}

QHash<int, QByteArray> PortListModel::roleNames() const
{
    return {
        {PortNameRole, "portName"},
        {CountryRole, "country"}
    };
}

void PortListModel::setPorts(const QStringList &names, const QStringList &countries)
{
    beginResetModel();
    m_names = names;
    m_countries = countries;
    endResetModel();
}

namespace {
PrepareViewModel::CreateAttach g_prepareAttach = nullptr;
}

PrepareViewModel::PrepareViewModel(QObject *parent)
    : QObject(parent)
    , m_repository(nullptr)
    , m_model(new RequirementListModel(this))
    , m_ports(new PortListModel(this))
    , m_nationality("US")
{
}

PrepareViewModel::PrepareViewModel(ITripRepository *repository, QObject *parent)
    : QObject(parent)
    , m_repository(repository)
    , m_model(new RequirementListModel(this))
    , m_ports(new PortListModel(this))
    , m_nationality("US")
{
    if (m_repository) {
        connect(&m_repository->notifier(), &TripRepositorySignals::changed,
            this, &PrepareViewModel::refresh);
        refresh();
    }
}

PrepareViewModel *PrepareViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    // One instance for every engine, on C++ ownership, matching Ports and
    // Memories: parenting to the first engine would let its destructor
    // delete the instance and leave this static dangling.
    Q_UNUSED(engine)
    static PrepareViewModel *instance = nullptr;
    if (!instance) {
        instance = new PrepareViewModel(static_cast<QObject *>(nullptr));
        if (g_prepareAttach) {
            g_prepareAttach(instance);
        }
    }
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

void PrepareViewModel::setCreateAttach(CreateAttach fn)
{
    g_prepareAttach = fn;
}

void PrepareViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_repository == repo)
        return;
    if (m_repository)
        disconnect(&m_repository->notifier(), nullptr, this, nullptr);
    m_repository = repo;
    if (m_repository) {
        connect(&m_repository->notifier(), &TripRepositorySignals::changed,
            this, &PrepareViewModel::refresh);
    }
    refresh();
}

RequirementListModel *PrepareViewModel::requirementModel() const
{
    return m_model;
}

PortListModel *PrepareViewModel::portModel() const
{
    return m_ports;
}

bool PrepareViewModel::isEmpty() const
{
    return !m_model || m_model->rowCount() == 0;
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
    if (!m_repository) {
        if (m_model && m_model->rowCount() > 0) {
            m_model->setRequirements({});
            emit requirementsChanged();
        }
        if (m_ports && m_ports->rowCount() > 0) {
            m_ports->setPorts({}, {});
            emit requirementsChanged();
        }
        return;
    }

    QVector<DayRow> days = m_repository->days();
    if (days.isEmpty()) {
        m_model->setRequirements({});
        m_ports->setPorts({}, {});
        emit requirementsChanged();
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

        const QString country = day.country.trimmed();
        if (!country.isEmpty() && !visitedCountries.contains(country))
            visitedCountries.append(country);
    }

    QVector<EntryRequirement> reqs;
    QStringList portNames;
    QStringList portCountries;

    const QVector<PrepareDisplayRow> rows = EntryRulesEvaluator::evaluate(
        tripEnd, m_passportExpiry, m_nationality, visitedCountries);
    for (const PrepareDisplayRow &row : rows) {
        reqs.append({
            row.country,
            row.requirementType,
            row.status,
            row.chip,
            tripStart,
            row.details,
        });
    }

    // Brief 22 K6. Port calls for the climate rail: port and disembark days
    // with a named port, deduplicated, in itinerary order.
    for (const auto &day : days) {
        const bool portCall = (day.kind == "port" || day.kind == "disembark")
            && !day.portName.trimmed().isEmpty();
        if (!portCall || portNames.contains(day.portName))
            continue;
        portNames.append(day.portName);
        portCountries.append(day.country);
    }

    m_model->setRequirements(reqs);
    m_ports->setPorts(portNames, portCountries);
    emit requirementsChanged();
}
