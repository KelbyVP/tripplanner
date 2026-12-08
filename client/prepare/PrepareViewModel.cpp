#include "PrepareViewModel.h"
#include "prepare/LuggageBalanceCalculator.h"
#include "prepare/PortClimateAdvisoryService.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "EntryRulesEvaluator.h"
#include "TripRepositorySignals.h"

#include <QSettings>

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
}

PrepareViewModel::PrepareViewModel(QObject *parent)
    : QObject(parent)
    , m_repository(nullptr)
    , m_model(new RequirementListModel(this))
    , m_ports(new PortListModel(this))
    , m_nationality("US")
{
    ensureReadouts();
}

PrepareViewModel::PrepareViewModel(ITripRepository *repository, QObject *parent)
    : QObject(parent)
    , m_repository(repository)
    , m_model(new RequirementListModel(this))
    , m_ports(new PortListModel(this))
    , m_nationality("US")
{
    ensureReadouts();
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
    // delete the instance and leave the cached pointer dangling.
    return qmlSingleton<PrepareViewModel>(engine, [] {
        auto *instance = new PrepareViewModel(static_cast<QObject *>(nullptr));
        instance->setProfilePersistenceEnabled(true);
        instance->loadSavedProfile();
        SessionInstall::fire(instance);
        return instance;
    });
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

QString PrepareViewModel::passportExpiryIso() const
{
    return m_passportExpiry.isValid() ? m_passportExpiry.toString(Qt::ISODate) : QString();
}

void PrepareViewModel::setPassportExpiry(const QDate &expiry)
{
    if (m_passportExpiry == expiry) {
        evaluate();
        return;
    }
    m_passportExpiry = expiry;
    if (m_persistProfile)
        saveProfile();
    emit profileChanged();
    evaluate();
}

void PrepareViewModel::setPassportExpiryIso(const QString &isoDate)
{
    const QString trimmed = isoDate.trimmed();
    const QDate parsed = trimmed.isEmpty() ? QDate() : QDate::fromString(trimmed.left(10), Qt::ISODate);
    setPassportExpiry(parsed);
}

void PrepareViewModel::setNationality(const QString &nationality)
{
    const QString cleaned = nationality.trimmed().isEmpty()
        ? QStringLiteral("US")
        : nationality.trimmed().toUpper();
    if (m_nationality == cleaned) {
        evaluate();
        return;
    }
    m_nationality = cleaned;
    if (m_persistProfile)
        saveProfile();
    emit profileChanged();
    evaluate();
}

void PrepareViewModel::loadSavedProfile()
{
    QSettings settings;
    const QString savedNat = settings.value(QStringLiteral("prepare/nationality")).toString().trimmed();
    const QString savedExp = settings.value(QStringLiteral("prepare/passport_expiry")).toString().trimmed();
    bool changed = false;
    if (!savedNat.isEmpty() && savedNat.toUpper() != m_nationality) {
        m_nationality = savedNat.toUpper();
        changed = true;
    }
    if (!savedExp.isEmpty()) {
        const QDate parsed = QDate::fromString(savedExp.left(10), Qt::ISODate);
        if (parsed.isValid() && parsed != m_passportExpiry) {
            m_passportExpiry = parsed;
            changed = true;
        }
    }
    if (changed) {
        emit profileChanged();
        evaluate();
    }
}

void PrepareViewModel::saveProfile() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("prepare/nationality"), m_nationality);
    settings.setValue(QStringLiteral("prepare/passport_expiry"), passportExpiryIso());
    settings.sync();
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

    // Brief 22 K6 + multi-trip destinations. Port calls and land destination
    // days with a named stop, deduplicated, in itinerary order (excluding
    // cruise embark and sea crossing rows).
    for (const auto &day : days) {
        const bool portCall = (day.kind == QLatin1String("port")
                               || day.kind == QLatin1String("disembark")
                               || day.kind == QLatin1String("drive")
                               || day.kind == QLatin1String("rest"))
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

void PrepareViewModel::ensureReadouts()
{
    // Only the two constructors call this, once each, before anything is built.
    Q_ASSERT(!m_luggage);
    m_luggage = TripPlanner::LuggageBalanceCalculator::create(nullptr, nullptr);
    connect(m_luggage, &TripPlanner::LuggageBalanceCalculator::weightsChanged,
            this, &PrepareViewModel::readoutChanged);
    m_climate = PortClimateAdvisoryService::create(nullptr, nullptr);
}

void PrepareViewModel::setMetric(bool metric)
{
    if (m_metric == metric)
        return;
    m_metric = metric;
    emit readoutChanged();
}

QString PrepareViewModel::formatWeight(double kg) const
{
    if (m_metric)
        return QString::number(kg, 'f', 1) + QStringLiteral(" kg");
    return QString::number(TripPlanner::LuggageBalanceCalculator::kgToLbs(kg), 'f', 1)
        + QStringLiteral(" lb");
}

double PrepareViewModel::clampedRatio(double weight, double limit)
{
    // The calculator's limits are fixed positive numbers and weights never go below zero.
    Q_ASSERT(limit > 0.0);
    return qBound(0.0, weight / limit, 1.0);
}

bool PrepareViewModel::nearLimit(double weight, double limit, bool over)
{
    return !over && limit > 0.0 && weight >= 0.9 * limit;
}

QString PrepareViewModel::checkedWeightLine() const
{
    return formatWeight(m_luggage->checkedWeight());
}

QString PrepareViewModel::carryOnWeightLine() const
{
    return formatWeight(m_luggage->carryOnWeight());
}

double PrepareViewModel::luggageRatio() const
{
    return clampedRatio(m_luggage->checkedWeight(), m_luggage->checkedLimit());
}

double PrepareViewModel::carryOnLuggageRatio() const
{
    return clampedRatio(m_luggage->carryOnWeight(), m_luggage->carryOnLimit());
}

bool PrepareViewModel::checkedNearLimit() const
{
    return nearLimit(m_luggage->checkedWeight(), m_luggage->checkedLimit(), m_luggage->isCheckedOver());
}

bool PrepareViewModel::carryOnNearLimit() const
{
    return nearLimit(m_luggage->carryOnWeight(), m_luggage->carryOnLimit(), m_luggage->isCarryOnOver());
}

QString PrepareViewModel::luggageWhyLine() const
{
    return m_luggage->bagLabel(QStringLiteral("checked")) + QStringLiteral(" ")
        + QString::number(m_luggage->checkedWeight(), 'f', 1) + QStringLiteral(" of ")
        + QString::number(m_luggage->checkedLimit(), 'f', 1) + QStringLiteral(" kg. ")
        + m_luggage->bagLabel(QStringLiteral("carryon")) + QStringLiteral(" ")
        + QString::number(m_luggage->carryOnWeight(), 'f', 1) + QStringLiteral(" of ")
        + QString::number(m_luggage->carryOnLimit(), 'f', 1) + QStringLiteral(" kg.");
}

QString PrepareViewModel::climateBadgeText(const QString &portName) const
{
    const PortClimate climate = m_climate->climateForPort(portName);
    if (climate.rainProbabilityPct >= 50)
        return QString::fromUtf8("\xF0\x9F\x8C\xA7 ") + QString::number(climate.rainProbabilityPct) + QStringLiteral("%");
    if (climate.windSpeedKmh > 20)
        return QString::fromUtf8("\xF0\x9F\x92\xA8 ") + QString::number(climate.windSpeedKmh) + QStringLiteral(" km/h");
    return QString::fromUtf8("\xE2\x98\x80 ") + QString::number(climate.rainProbabilityPct) + QStringLiteral("%");
}

QString PrepareViewModel::climateTempLine(const QString &portName) const
{
    const PortClimate climate = m_climate->climateForPort(portName);
    return QString::number(climate.tempMinC) + QString::fromUtf8("\xC2\xB0\xE2\x80\x93")
        + QString::number(climate.tempMaxC) + QString::fromUtf8("\xC2\xB0" "C");
}

QString PrepareViewModel::climateAdvisoryText(const QString &portName) const
{
    return m_climate->climateForPort(portName).advisoryText;
}

QStringList PrepareViewModel::climateLayers(const QString &portName) const
{
    return m_climate->recommendedLayers(portName);
}

