#include "PrepareViewModel.h"
#include "prepare/DocumentVaultService.h"
#include "prepare/LuggageBalanceCalculator.h"
#include "prepare/MedPlanService.h"
#include "prepare/PortClimateAdvisoryService.h"
#include "prepare/TaskInboxService.h"
#include "prepare/WardrobeService.h"

#include "AppPaths.h"
#include "EntryRulesEvaluator.h"
#include "PackItemStore.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"
#include "TravelerId.h"
#include "TripGateViewModel.h"
#include "TripRepositorySignals.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QVariantMap>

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

PrepareViewModel::PrepareViewModel(QObject *parent)
    : QObject(parent)
    , m_repository(nullptr)
    , m_model(new RequirementListModel(this))
    , m_ports(new PortListModel(this))
    , m_nationality(QStringLiteral("US"))
{
    ensureReadouts();
}

PrepareViewModel::PrepareViewModel(ITripRepository *repository, QObject *parent)
    : QObject(parent)
    , m_repository(repository)
    , m_model(new RequirementListModel(this))
    , m_ports(new PortListModel(this))
    , m_nationality(QStringLiteral("US"))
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
    return qmlSingleton<PrepareViewModel>(engine, [] {
        auto *instance = new PrepareViewModel(static_cast<QObject *>(nullptr));
        instance->setProfilePersistenceEnabled(true);
        instance->loadSavedProfile();
        if (TripGateViewModel *gate = TripGateViewModel::instance()) {
            instance->setActiveTripId(gate->activeTripId());
            QObject::connect(gate, &TripGateViewModel::tripActivated, instance,
                             [instance](const QString &tripId) {
                                 instance->setActiveTripId(tripId);
                             });
        }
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

void PrepareViewModel::setPackItemStore(PackItemStore *store)
{
    m_packStore = store;
}

void PrepareViewModel::setActiveTripId(const QString &tripId)
{
    const QString trimmed = tripId.trimmed();
    if (m_activeTripId == trimmed)
        return;
    m_activeTripId = trimmed;
    if (m_tasks)
        m_tasks->setActiveTripId(m_activeTripId);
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

QString PrepareViewModel::entrySourceCitation() const
{
    return DocumentVaultService::defaultSourceCitation();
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

void PrepareViewModel::setProfilePersistenceEnabled(bool enabled)
{
    m_persistProfile = enabled;
    if (enabled) {
        m_tasks->setStoragePath(TaskInboxService::defaultStoragePath());
        m_vault->setStoragePath(DocumentVaultService::defaultStoragePath());
        m_meds->setStoragePath(MedPlanService::defaultStoragePath());
        m_wardrobe->setStoragePath(WardrobeService::defaultStoragePath());
    }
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
    if (settings.contains(QStringLiteral("prepare/checked_limit_kg"))) {
        const double checkedLim = settings.value(QStringLiteral("prepare/checked_limit_kg")).toDouble();
        if (checkedLim >= 1.0)
            m_luggage->setCheckedLimitKg(checkedLim);
    }
    if (settings.contains(QStringLiteral("prepare/carryon_limit_kg"))) {
        const double carryLim = settings.value(QStringLiteral("prepare/carryon_limit_kg")).toDouble();
        if (carryLim >= 1.0)
            m_luggage->setCarryOnLimitKg(carryLim);
    }
    syncProfileFromVault();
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
    settings.setValue(QStringLiteral("prepare/checked_limit_kg"), m_luggage->checkedLimit());
    settings.setValue(QStringLiteral("prepare/carryon_limit_kg"), m_luggage->carryOnLimit());
    settings.sync();
}

void PrepareViewModel::refresh()
{
    if (m_meds)
        m_meds->setItineraryDays(m_repository ? m_repository->days() : QVector<DayRow>{});
    evaluate();
}

void PrepareViewModel::syncProfileFromVault()
{
    if (!m_vault)
        return;
    const VaultDocument pass = m_vault->primaryPassport();
    if (pass.id.isEmpty())
        return;

    bool changed = false;
    if (!pass.nationality.isEmpty() && pass.nationality != m_nationality) {
        m_nationality = pass.nationality;
        changed = true;
    }
    const QDate parsed = QDate::fromString(pass.expiresOnIso.left(10), Qt::ISODate);
    if (parsed.isValid() && parsed != m_passportExpiry) {
        m_passportExpiry = parsed;
        changed = true;
    }
    if (changed) {
        if (m_persistProfile)
            saveProfile();
        emit profileChanged();
    }
    evaluate();
}

void PrepareViewModel::updateTravelerReadiness(const QDate &tripEnd, const QStringList &visitedCountries)
{
    m_travelerReadinessSummary.clear();
    m_travelerReadinessDetails.clear();
    if (!m_vault)
        return;

    const QStringList names = m_vault->travelers();
    if (names.isEmpty())
        return;

    QStringList chips;
    QStringList detailLines;
    for (const QString &traveler : names) {
        const VaultDocument pass = m_vault->primaryPassport(traveler);
        const QString nat = pass.nationality.isEmpty() ? m_nationality : pass.nationality;
        const QDate exp = QDate::fromString(pass.expiresOnIso.left(10), Qt::ISODate);

        bool actionNeeded = !exp.isValid();
        if (!tripEnd.isNull()) {
            const QVector<PrepareDisplayRow> rows =
                EntryRulesEvaluator::evaluate(tripEnd, exp, nat, visitedCountries);
            if (!rows.isEmpty() && rows.first().status == QLatin1String("action_needed"))
                actionNeeded = true;
        } else {
            actionNeeded = !exp.isValid() || exp < m_vault->referenceDate().addDays(180);
        }

        const QString mark = actionNeeded ? QString::fromUtf8("\xE2\x9A\xA0")
                                          : QString::fromUtf8("\xE2\x9C\x93");
        chips.append(traveler + QLatin1Char(' ') + mark);
        detailLines.append(traveler + QStringLiteral(" (") + nat + QStringLiteral(") ")
                           + (exp.isValid() ? exp.toString(Qt::ISODate) : QStringLiteral("no passport date"))
                           + QStringLiteral(" ") + mark);
    }

    const QString sep = QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" ");
    m_travelerReadinessSummary = chips.join(sep);
    detailLines.append(DocumentVaultService::defaultSourceCitation());
    m_travelerReadinessDetails = detailLines.join(QStringLiteral("\n"));
}

void PrepareViewModel::evaluate()
{
    if (!m_repository) {
        updateTravelerReadiness(QDate(), {});
        if (m_model && m_model->rowCount() > 0)
            m_model->setRequirements({});
        if (m_ports && m_ports->rowCount() > 0)
            m_ports->setPorts({}, {});
        emit requirementsChanged();
        return;
    }

    const QVector<DayRow> days = m_repository->days();
    if (days.isEmpty()) {
        updateTravelerReadiness(QDate(), {});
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

    updateTravelerReadiness(tripEnd, visitedCountries);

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
    Q_ASSERT(!m_luggage);
    m_luggage = TripPlanner::LuggageBalanceCalculator::create(nullptr, nullptr);
    connect(m_luggage, &TripPlanner::LuggageBalanceCalculator::weightsChanged,
            this, &PrepareViewModel::readoutChanged);
    m_climate = PortClimateAdvisoryService::create(nullptr, nullptr);

    m_tasks = new TaskInboxService(this);
    m_vault = new DocumentVaultService(this);
    m_vault->setTaskInbox(m_tasks);
    m_meds = new MedPlanService(this);
    m_wardrobe = new WardrobeService(this);

    connect(m_tasks, &TaskInboxService::tasksChanged, this, &PrepareViewModel::tasksChanged);
    connect(m_vault, &DocumentVaultService::documentsChanged, this, [this] {
        syncProfileFromVault();
        emit vaultChanged();
    });
    connect(m_meds, &MedPlanService::medPlanChanged, this, &PrepareViewModel::medPlanChanged);
    connect(m_wardrobe, &WardrobeService::wardrobeChanged, this, &PrepareViewModel::wardrobeChanged);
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

double PrepareViewModel::checkedLimitKg() const
{
    return m_luggage->checkedLimit();
}

double PrepareViewModel::carryOnLimitKg() const
{
    return m_luggage->carryOnLimit();
}

QString PrepareViewModel::checkedLimitLine() const
{
    return formatWeight(m_luggage->checkedLimit());
}

QString PrepareViewModel::carryOnLimitLine() const
{
    return formatWeight(m_luggage->carryOnLimit());
}

void PrepareViewModel::setCheckedLimitKg(double limitKg)
{
    m_luggage->setCheckedLimitKg(limitKg);
    if (m_persistProfile)
        saveProfile();
    emit readoutChanged();
}

void PrepareViewModel::setCarryOnLimitKg(double limitKg)
{
    m_luggage->setCarryOnLimitKg(limitKg);
    if (m_persistProfile)
        saveProfile();
    emit readoutChanged();
}

void PrepareViewModel::syncLuggageFromPack()
{
    double checkedKg = 0.0;
    double carryOnKg = 0.0;
    bool foundExplicitSource = false;

    if (m_repository) {
        const QJsonArray plans = m_repository->packingPlans();
        if (!plans.isEmpty()) {
            foundExplicitSource = true;
            const QString tid = m_repository->packingTravelerId();
            QJsonObject selected = plans.at(0).toObject();
            for (const QJsonValue &v : plans) {
                const QJsonObject p = v.toObject();
                if (!tid.isEmpty() && travelerIdOf(p) == tid) {
                    selected = p;
                    break;
                }
            }
            for (const QJsonValue &lv : selected.value(QStringLiteral("lines")).toArray()) {
                const QJsonObject line = lv.toObject();
                const QString dec = line.value(QStringLiteral("decision")).toString();
                if (!dec.isEmpty() && dec != QLatin1String("include"))
                    continue;
                const QString cat = line.value(QStringLiteral("category")).toString();
                const double w = TripPlanner::LuggageBalanceCalculator::estimateItemWeightKg(
                    cat, line.value(QStringLiteral("weight_kg")).toDouble(0.0));
                if (TripPlanner::LuggageBalanceCalculator::isCarryOnCategory(cat))
                    carryOnKg += w;
                else
                    checkedKg += w;
            }
        }
    }

    if (m_packStore) {
        foundExplicitSource = true;
        for (const CustomPackItem &item : m_packStore->forTrip(m_activeTripId)) {
            const double w = TripPlanner::LuggageBalanceCalculator::estimateItemWeightKg(
                item.category, item.weightKg);
            if (TripPlanner::LuggageBalanceCalculator::isCarryOnCategory(item.category))
                carryOnKg += w;
            else
                checkedKg += w;
        }
    }

    if (!foundExplicitSource && m_luggage->hasRecordedPackEstimate()) {
        checkedKg = m_luggage->recordedPackCheckedKg();
        carryOnKg = m_luggage->recordedPackCarryOnKg();
    }

    m_luggage->setContentsWeightKg(QStringLiteral("checked"), checkedKg);
    m_luggage->setContentsWeightKg(QStringLiteral("carryon"), carryOnKg);
    emit readoutChanged();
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

// --- Tasks & Document Vault ---

QVariantList PrepareViewModel::taskItems() const
{
    QVariantList out;
    for (const PrepareTaskItem &t : m_tasks->filteredTasks()) {
        QVariantMap row;
        row.insert(QStringLiteral("id"), t.id);
        row.insert(QStringLiteral("title"), t.title);
        row.insert(QStringLiteral("traveler"), t.traveler);
        row.insert(QStringLiteral("actByIso"), t.actByIso);
        row.insert(QStringLiteral("urgency"), t.urgency);
        row.insert(QStringLiteral("standingWatch"), t.standingWatch);
        row.insert(QStringLiteral("status"), t.status);
        row.insert(QStringLiteral("windowRatio"), t.windowRatio);
        QString meta = t.traveler.isEmpty() ? QStringLiteral("Personal") : t.traveler;
        if (!t.actByIso.isEmpty())
            meta += QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" Act by ") + t.actByIso;
        if (t.standingWatch)
            meta += QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" Watch");
        if (!t.dismissReason.isEmpty())
            meta += QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" ") + t.dismissReason;
        row.insert(QStringLiteral("metaLine"), meta);
        out.append(row);
    }
    return out;
}

QVariantList PrepareViewModel::taskFilterOptions() const
{
    const auto opt = [](const QString &key, const QString &label) {
        QVariantMap m;
        m.insert(QStringLiteral("key"), key);
        m.insert(QStringLiteral("label"), label);
        return m;
    };
    return {
        opt(QStringLiteral("all"), QStringLiteral("All")),
        opt(QStringLiteral("mine"), QStringLiteral("Mine")),
        opt(QStringLiteral("trip"), QStringLiteral("Trip")),
        opt(QStringLiteral("watches"), QStringLiteral("Watches")),
        opt(QStringLiteral("confirmed"), QStringLiteral("Confirmed"))
    };
}

QString PrepareViewModel::taskFilter() const
{
    return m_tasks->activeFilter();
}

void PrepareViewModel::setTaskFilter(const QString &filter)
{
    m_tasks->setActiveFilter(filter);
}

double PrepareViewModel::taskDrainingRatio() const
{
    return m_tasks->drainingProgressRatio();
}

QString PrepareViewModel::taskProgressLine() const
{
    const int open = m_tasks->openCount();
    const int done = m_tasks->resolvedCount();
    return QStringLiteral("%1 open ").arg(open) + QChar(0x00B7)
        + QStringLiteral(" %1 resolved").arg(done);
}

QVariantList PrepareViewModel::vaultDocuments() const
{
    QVariantList out;
    for (const VaultDocument &d : m_vault->documents()) {
        QVariantMap row;
        row.insert(QStringLiteral("id"), d.id);
        row.insert(QStringLiteral("traveler"), d.traveler);
        row.insert(QStringLiteral("docType"), d.docType);
        row.insert(QStringLiteral("nationality"), d.nationality);
        row.insert(QStringLiteral("numberMasked"), d.numberMasked);
        row.insert(QStringLiteral("expiresOnIso"), d.expiresOnIso);
        row.insert(QStringLiteral("watchRuleLine"), d.watchRuleLine);
        row.insert(QStringLiteral("confirmedOnIso"), d.confirmedOnIso);
        row.insert(QStringLiteral("sourceCitation"), d.sourceCitation);
        const QString titleLine = d.traveler + QStringLiteral(" ")
            + d.docType.toUpper() + QStringLiteral(" (") + d.nationality + QStringLiteral(") ")
            + d.numberMasked;
        const QString subLine = QStringLiteral("Exp ") + d.expiresOnIso
            + QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" ") + d.watchRuleLine
            + QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" ") + d.sourceCitation;
        row.insert(QStringLiteral("titleLine"), titleLine);
        row.insert(QStringLiteral("subLine"), subLine);
        out.append(row);
    }
    return out;
}

QStringList PrepareViewModel::docTypeChoices() const
{
    return {
        QStringLiteral("passport"),
        QStringLiteral("visa"),
        QStringLiteral("insurance"),
        QStringLiteral("vaccination")
    };
}

QString PrepareViewModel::addInboxTask(const QString &title,
                                       const QString &traveler,
                                       const QString &actByIso)
{
    m_taskRefusalLine.clear();
    return m_tasks->addTask(title, traveler, actByIso, {}, false, m_activeTripId);
}

bool PrepareViewModel::completeInboxTask(const QString &id)
{
    m_taskRefusalLine.clear();
    return m_tasks->completeTask(id);
}

bool PrepareViewModel::snoozeInboxTask(const QString &id)
{
    m_taskRefusalLine.clear();
    return m_tasks->snoozeTask(id);
}

bool PrepareViewModel::dismissInboxTask(const QString &id, const QString &reason)
{
    if (!m_tasks->dismissTask(id, reason)) {
        m_taskRefusalLine = QStringLiteral("Enter a reason before dismissing a task.");
        emit tasksChanged();
        return false;
    }
    m_taskRefusalLine.clear();
    emit tasksChanged();
    return true;
}

QString PrepareViewModel::addVaultDocument(const QString &traveler,
                                           const QString &docType,
                                           const QString &nationality,
                                           const QString &number,
                                           const QString &expiresOnIso)
{
    return m_vault->addDocument(traveler, docType, nationality, number, expiresOnIso);
}

bool PrepareViewModel::removeVaultDocument(const QString &id)
{
    return m_vault->removeDocument(id);
}

// --- Health & Medication ---

int PrepareViewModel::currentTripDayCount() const
{
    if (!m_repository)
        return 7;
    const QVector<DayRow> days = m_repository->days();
    return days.isEmpty() ? 7 : days.size();
}

QDate PrepareViewModel::currentDepartureDate() const
{
    if (!m_repository)
        return {};
    QDate first;
    for (const DayRow &d : m_repository->days()) {
        if (d.date.isValid() && (!first.isValid() || d.date < first))
            first = d.date;
    }
    return first;
}

QVariantList PrepareViewModel::medItems() const
{
    const int tripDays = currentTripDayCount();
    const QDate dep = currentDepartureDate();
    QVariantList out;
    for (const MedicationItem &m : m_meds->medications()) {
        QVariantMap row;
        const int req = MedPlanService::requiredSupply(tripDays, m.dailyDoses);
        const int shortfall = m_meds->shortfallFor(m.id, tripDays);
        const QString alert = m_meds->refillAlertFor(m.id, tripDays, dep);
        row.insert(QStringLiteral("id"), m.id);
        row.insert(QStringLiteral("name"), m.name);
        row.insert(QStringLiteral("shortfall"), shortfall);
        row.insert(QStringLiteral("intervalCritical"), m.intervalCritical);
        row.insert(QStringLiteral("titleLine"),
                   m.name + QStringLiteral(" ") + m.dose
                   + QStringLiteral(" (") + QString::number(m.dailyDoses)
                   + QStringLiteral("x/day, ") + QString::number(m.intervalHours)
                   + QStringLiteral("h)"));
        row.insert(QStringLiteral("supplyLine"),
                   QStringLiteral("Need %1 (incl +3d) ").arg(req) + QChar(0x00B7)
                   + QStringLiteral(" On hand %1").arg(m.onHandCount));
        row.insert(QStringLiteral("alertLine"), alert);
        out.append(row);
    }
    return out;
}

QVariantList PrepareViewModel::medScheduleRows() const
{
    const QVector<DayRow> days = m_repository ? m_repository->days() : m_meds->itineraryDays();
    QVariantList out;
    for (const MedDosingTransition &tr : m_meds->buildDosingSchedule(days)) {
        QVariantMap row;
        row.insert(QStringLiteral("dateIso"), tr.dateIso);
        row.insert(QStringLiteral("medName"), tr.medName);
        row.insert(QStringLiteral("conflictFlag"), tr.conflictFlag);
        row.insert(QStringLiteral("headline"),
                   tr.dateIso + QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" ") + tr.medName);
        row.insert(QStringLiteral("scheduleLine"), tr.scheduleLine);
        row.insert(QStringLiteral("advisoryLine"), tr.advisoryLine);
        out.append(row);
    }
    return out;
}

QStringList PrepareViewModel::medChecklistLines() const
{
    return m_meds->checklistLines();
}

QString PrepareViewModel::medPrescriberLine() const
{
    return MedPlanService::prescriberAdvisory();
}

QString PrepareViewModel::emergencyBloodType() const
{
    return m_meds->emergencyCard().bloodType;
}

QString PrepareViewModel::emergencyAllergies() const
{
    return m_meds->emergencyCard().allergies;
}

QString PrepareViewModel::emergencyConditions() const
{
    return m_meds->emergencyCard().conditions;
}

QString PrepareViewModel::emergencyContact() const
{
    return m_meds->emergencyCard().emergencyContact;
}

bool PrepareViewModel::emergencyShareTrip() const
{
    return m_meds->emergencyCard().shareWithTripScope;
}

QString PrepareViewModel::addMedItem(const QString &name,
                                     const QString &dose,
                                     int dailyDoses,
                                     int intervalHours,
                                     bool intervalCritical,
                                     int onHandCount,
                                     bool refrigerated,
                                     bool sharps,
                                     bool controlledSubstance)
{
    return m_meds->addMedication(name, dose, dailyDoses, intervalHours,
                                 intervalCritical, onHandCount, 7,
                                 refrigerated, sharps, controlledSubstance);
}

bool PrepareViewModel::removeMedItem(const QString &id)
{
    return m_meds->removeMedication(id);
}

void PrepareViewModel::saveEmergencyCard(const QString &bloodType,
                                         const QString &allergies,
                                         const QString &conditions,
                                         const QString &emergencyContact,
                                         bool shareWithTripScope)
{
    EmergencyCard card;
    card.bloodType = bloodType.trimmed();
    card.allergies = allergies.trimmed();
    card.conditions = conditions.trimmed();
    card.emergencyContact = emergencyContact.trimmed();
    card.shareWithTripScope = shareWithTripScope;
    m_meds->setEmergencyCard(card);
}

bool PrepareViewModel::exportMedPlanHtml(const QString &filePath)
{
    const QString target = filePath.trimmed().isEmpty()
        ? (AppPaths::appData() + QStringLiteral("/med_schedule_export.html"))
        : filePath.trimmed();
    const QVector<DayRow> days = m_repository ? m_repository->days() : m_meds->itineraryDays();
    const bool ok = m_meds->exportScheduleHtml(target, days, currentTripDayCount());
    m_medExportStatusLine = ok
        ? (QStringLiteral("Exported HTML -> ") + target)
        : QStringLiteral("Could not export medication HTML.");
    emit medPlanChanged();
    return ok;
}

// --- Wardrobe, Outfits, Try-On & Private Couple Module ---

QVariantList PrepareViewModel::wardrobeItems() const
{
    QVariantList out;
    for (const WardrobeItem &item : m_wardrobe->publicSafeItems()) {
        QVariantMap row;
        row.insert(QStringLiteral("id"), item.id);
        row.insert(QStringLiteral("name"), item.name);
        row.insert(QStringLiteral("locked"), item.locked);
        row.insert(QStringLiteral("titleLine"),
                   item.name + QStringLiteral(" (") + item.category + QStringLiteral(")"));
        row.insert(QStringLiteral("metaLine"),
                   item.formality + QStringLiteral(" ") + QChar(0x00B7)
                   + QStringLiteral(" ") + item.warmth + QStringLiteral(" ") + QChar(0x00B7)
                   + QStringLiteral(" ") + QString::number(item.weightKg, 'f', 2) + QStringLiteral(" kg"));
        out.append(row);
    }
    return out;
}

QVariantList PrepareViewModel::outfitRows() const
{
    QVariantList out;
    for (const WardrobeOutfit &o : m_wardrobe->outfits()) {
        QStringList names;
        for (const QString &itemId : o.itemIds) {
            const WardrobeItem item = m_wardrobe->itemById(itemId);
            if (!item.id.isEmpty() && !item.privateCoupleOnly)
                names.append(item.name);
        }
        QVariantMap row;
        row.insert(QStringLiteral("id"), o.id);
        row.insert(QStringLiteral("headline"),
                   o.dayIso + QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" ") + o.occasionLabel);
        row.insert(QStringLiteral("itemsLine"),
                   names.isEmpty() ? QStringLiteral("No garments assigned") : names.join(QStringLiteral(", ")));
        out.append(row);
    }
    return out;
}

QVariantList PrepareViewModel::tryOnRows() const
{
    QVariantList out;
    for (const WardrobeTryOnRow &r : m_wardrobe->tryOnRows()) {
        QVariantMap row;
        row.insert(QStringLiteral("jobId"), r.jobId);
        row.insert(QStringLiteral("itemName"), r.itemName);
        row.insert(QStringLiteral("statusLine"), r.itemName + QStringLiteral(" - ") + r.statusLine);
        out.append(row);
    }
    return out;
}

QVariantList PrepareViewModel::privateCoupleItems() const
{
    QVariantList out;
    for (const WardrobeItem &item : m_wardrobe->privateCoupleItems()) {
        QVariantMap row;
        row.insert(QStringLiteral("id"), item.id);
        row.insert(QStringLiteral("titleLine"), item.name);
        row.insert(QStringLiteral("notesLine"), item.privateNotes);
        out.append(row);
    }
    return out;
}

QStringList PrepareViewModel::formalityChoices() const
{
    return {
        QStringLiteral("casual"),
        QStringLiteral("smart"),
        QStringLiteral("formal")
    };
}

QStringList PrepareViewModel::warmthChoices() const
{
    return {
        QStringLiteral("cool"),
        QStringLiteral("mild"),
        QStringLiteral("warm")
    };
}

QString PrepareViewModel::wardrobeQuotaLine() const
{
    return m_wardrobe->quotaSummaryLine();
}

double PrepareViewModel::wardrobeQuotaRatio() const
{
    return m_wardrobe->quotaFeasibilityRatio();
}

QString PrepareViewModel::wardrobeTryOnRefusalLine() const
{
    return m_wardrobe->tryOnRefusalLine();
}

bool PrepareViewModel::coupleScopeEnabled() const
{
    return m_wardrobe->coupleScopeEnabled();
}

void PrepareViewModel::setCoupleScopeEnabled(bool enabled)
{
    m_wardrobe->setCoupleScopeEnabled(enabled);
}

QString PrepareViewModel::addWardrobeGarment(const QString &name,
                                             const QString &category,
                                             const QString &formality,
                                             const QString &warmth)
{
    return m_wardrobe->addItem(name, category, formality, warmth);
}

bool PrepareViewModel::removeWardrobeGarment(const QString &id)
{
    return m_wardrobe->removeItem(id);
}

bool PrepareViewModel::toggleWardrobeLock(const QString &id)
{
    return m_wardrobe->setItemLocked(id, !m_wardrobe->isItemLocked(id));
}

int PrepareViewModel::importWardrobeFolder(const QString &dirPath)
{
    return m_wardrobe->importFolder(dirPath);
}

bool PrepareViewModel::assignRecommendedOutfit(const QString &dayIso,
                                               const QString &occasionLabel,
                                               const QString &formality)
{
    const QString cleanDay = dayIso.trimmed().isEmpty()
        ? QStringLiteral("2026-10-05")
        : dayIso.trimmed();
    const QString cleanOcc = occasionLabel.trimmed().isEmpty()
        ? QStringLiteral("Evening Dining")
        : occasionLabel.trimmed();
    const QStringList picks = m_wardrobe->recommendOutfit(cleanDay, cleanOcc, formality, QStringLiteral("mild"));
    return m_wardrobe->assignOutfit(cleanDay, cleanOcc, picks);
}

bool PrepareViewModel::rejectWardrobeGarment(const QString &itemId, const QString &reason)
{
    return m_wardrobe->recordRejectReason(itemId, reason);
}

bool PrepareViewModel::queueWardrobeTryOn(const QString &itemId, bool consentGranted)
{
    return m_wardrobe->requestTryOn(itemId, consentGranted);
}

QString PrepareViewModel::addPrivateCoupleGarment(const QString &name,
                                                  const QString &category,
                                                  const QString &privateNote)
{
    return m_wardrobe->addPrivateCoupleItem(name, category, privateNote);
}
