#pragma once

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>

#include "ITripRepository.h"

struct EntryRequirement {
    QString country;
    QString requirementType;
    QString status;
    QString chip;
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
class TaskInboxService;
class DocumentVaultService;
class MedPlanService;
class WardrobeService;
class PackItemStore;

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
    Q_PROPERTY(double checkedLimitKg READ checkedLimitKg WRITE setCheckedLimitKg NOTIFY readoutChanged)
    Q_PROPERTY(double carryOnLimitKg READ carryOnLimitKg WRITE setCarryOnLimitKg NOTIFY readoutChanged)
    Q_PROPERTY(QString checkedLimitLine READ checkedLimitLine NOTIFY readoutChanged)
    Q_PROPERTY(QString carryOnLimitLine READ carryOnLimitLine NOTIFY readoutChanged)
    Q_PROPERTY(QString syncFromPackLabel READ syncFromPackLabel CONSTANT)
    Q_PROPERTY(QString minusLimitLabel READ minusLimitLabel CONSTANT)
    Q_PROPERTY(QString plusLimitLabel READ plusLimitLabel CONSTANT)

    Q_PROPERTY(QString nationality READ nationality WRITE setNationality NOTIFY profileChanged)
    Q_PROPERTY(QString passportExpiryIso READ passportExpiryIso WRITE setPassportExpiryIso NOTIFY profileChanged)
    Q_PROPERTY(QString travelerReadinessSummary READ travelerReadinessSummary NOTIFY requirementsChanged)
    Q_PROPERTY(QString travelerReadinessDetails READ travelerReadinessDetails NOTIFY requirementsChanged)
    Q_PROPERTY(QString entrySourceCitation READ entrySourceCitation CONSTANT)
    Q_PROPERTY(QString sourceCitationTitle READ sourceCitationTitle CONSTANT)

    Q_PROPERTY(QString packTabLabel READ packTabLabel CONSTANT)
    Q_PROPERTY(QString readinessTabLabel READ readinessTabLabel CONSTANT)
    Q_PROPERTY(QString tasksTabLabel READ tasksTabLabel CONSTANT)
    Q_PROPERTY(QString healthTabLabel READ healthTabLabel CONSTANT)
    Q_PROPERTY(QString wardrobeTabLabel READ wardrobeTabLabel CONSTANT)

    // Tasks & Document Vault QML surface
    Q_PROPERTY(QVariantList taskItems READ taskItems NOTIFY tasksChanged)
    Q_PROPERTY(QVariantList taskFilterOptions READ taskFilterOptions CONSTANT)
    Q_PROPERTY(QString taskFilter READ taskFilter WRITE setTaskFilter NOTIFY tasksChanged)
    Q_PROPERTY(double taskDrainingRatio READ taskDrainingRatio NOTIFY tasksChanged)
    Q_PROPERTY(QString taskProgressLine READ taskProgressLine NOTIFY tasksChanged)
    Q_PROPERTY(QString tasksHeaderLabel READ tasksHeaderLabel CONSTANT)
    Q_PROPERTY(QString tasksEmptyLine READ tasksEmptyLine CONSTANT)
    Q_PROPERTY(QString addTaskLabel READ addTaskLabel CONSTANT)
    Q_PROPERTY(QString taskTitlePlaceholder READ taskTitlePlaceholder CONSTANT)
    Q_PROPERTY(QString taskTravelerPlaceholder READ taskTravelerPlaceholder CONSTANT)
    Q_PROPERTY(QString taskDatePlaceholder READ taskDatePlaceholder CONSTANT)
    Q_PROPERTY(QString dismissReasonPlaceholder READ dismissReasonPlaceholder CONSTANT)
    Q_PROPERTY(QString completeActionLabel READ completeActionLabel CONSTANT)
    Q_PROPERTY(QString snoozeActionLabel READ snoozeActionLabel CONSTANT)
    Q_PROPERTY(QString dismissActionLabel READ dismissActionLabel CONSTANT)
    Q_PROPERTY(QString taskRefusalLine READ taskRefusalLine NOTIFY tasksChanged)

    Q_PROPERTY(QVariantList vaultDocuments READ vaultDocuments NOTIFY vaultChanged)
    Q_PROPERTY(QStringList docTypeChoices READ docTypeChoices CONSTANT)
    Q_PROPERTY(QString vaultHeaderLabel READ vaultHeaderLabel CONSTANT)
    Q_PROPERTY(QString vaultEmptyLine READ vaultEmptyLine CONSTANT)
    Q_PROPERTY(QString addDocLabel READ addDocLabel CONSTANT)
    Q_PROPERTY(QString docTravelerPlaceholder READ docTravelerPlaceholder CONSTANT)
    Q_PROPERTY(QString docNatPlaceholder READ docNatPlaceholder CONSTANT)
    Q_PROPERTY(QString docNumberPlaceholder READ docNumberPlaceholder CONSTANT)
    Q_PROPERTY(QString docExpiryPlaceholder READ docExpiryPlaceholder CONSTANT)
    Q_PROPERTY(QString removeActionLabel READ removeActionLabel CONSTANT)

    // Health & Medication QML surface
    Q_PROPERTY(QVariantList medItems READ medItems NOTIFY medPlanChanged)
    Q_PROPERTY(QVariantList medScheduleRows READ medScheduleRows NOTIFY medPlanChanged)
    Q_PROPERTY(QStringList medChecklistLines READ medChecklistLines NOTIFY medPlanChanged)
    Q_PROPERTY(QString medPrescriberLine READ medPrescriberLine CONSTANT)
    Q_PROPERTY(QString medHeaderLabel READ medHeaderLabel CONSTANT)
    Q_PROPERTY(QString medEmptyLine READ medEmptyLine CONSTANT)
    Q_PROPERTY(QString medAddLabel READ medAddLabel CONSTANT)
    Q_PROPERTY(QString medNamePlaceholder READ medNamePlaceholder CONSTANT)
    Q_PROPERTY(QString medDosePlaceholder READ medDosePlaceholder CONSTANT)
    Q_PROPERTY(QString medOnHandPlaceholder READ medOnHandPlaceholder CONSTANT)
    Q_PROPERTY(QString medCriticalLabel READ medCriticalLabel CONSTANT)
    Q_PROPERTY(QString medFridgeLabel READ medFridgeLabel CONSTANT)
    Q_PROPERTY(QString medSharpsLabel READ medSharpsLabel CONSTANT)
    Q_PROPERTY(QString medControlledLabel READ medControlledLabel CONSTANT)
    Q_PROPERTY(QString medScheduleHeaderLabel READ medScheduleHeaderLabel CONSTANT)
    Q_PROPERTY(QString medChecklistHeaderLabel READ medChecklistHeaderLabel CONSTANT)
    Q_PROPERTY(QString medEmergencyHeaderLabel READ medEmergencyHeaderLabel CONSTANT)
    Q_PROPERTY(QString medExportLabel READ medExportLabel CONSTANT)
    Q_PROPERTY(QString medExportStatusLine READ medExportStatusLine NOTIFY medPlanChanged)
    Q_PROPERTY(QString emergencyBloodType READ emergencyBloodType NOTIFY medPlanChanged)
    Q_PROPERTY(QString emergencyAllergies READ emergencyAllergies NOTIFY medPlanChanged)
    Q_PROPERTY(QString emergencyConditions READ emergencyConditions NOTIFY medPlanChanged)
    Q_PROPERTY(QString emergencyContact READ emergencyContact NOTIFY medPlanChanged)
    Q_PROPERTY(bool emergencyShareTrip READ emergencyShareTrip NOTIFY medPlanChanged)
    Q_PROPERTY(QString emergencyBloodPlaceholder READ emergencyBloodPlaceholder CONSTANT)
    Q_PROPERTY(QString emergencyAllergiesPlaceholder READ emergencyAllergiesPlaceholder CONSTANT)
    Q_PROPERTY(QString emergencyConditionsPlaceholder READ emergencyConditionsPlaceholder CONSTANT)
    Q_PROPERTY(QString emergencyContactPlaceholder READ emergencyContactPlaceholder CONSTANT)
    Q_PROPERTY(QString emergencyShareLabel READ emergencyShareLabel CONSTANT)
    Q_PROPERTY(QString emergencySaveLabel READ emergencySaveLabel CONSTANT)

    // Wardrobe, Outfits, Try-On & Couple Module QML surface
    Q_PROPERTY(QVariantList wardrobeItems READ wardrobeItems NOTIFY wardrobeChanged)
    Q_PROPERTY(QVariantList outfitRows READ outfitRows NOTIFY wardrobeChanged)
    Q_PROPERTY(QVariantList tryOnRows READ tryOnRows NOTIFY wardrobeChanged)
    Q_PROPERTY(QVariantList privateCoupleItems READ privateCoupleItems NOTIFY wardrobeChanged)
    Q_PROPERTY(QStringList formalityChoices READ formalityChoices CONSTANT)
    Q_PROPERTY(QStringList warmthChoices READ warmthChoices CONSTANT)
    Q_PROPERTY(QString wardrobeQuotaLine READ wardrobeQuotaLine NOTIFY wardrobeChanged)
    Q_PROPERTY(double wardrobeQuotaRatio READ wardrobeQuotaRatio NOTIFY wardrobeChanged)
    Q_PROPERTY(QString wardrobeHeaderLabel READ wardrobeHeaderLabel CONSTANT)
    Q_PROPERTY(QString wardrobeEmptyLine READ wardrobeEmptyLine CONSTANT)
    Q_PROPERTY(QString wardrobeAddLabel READ wardrobeAddLabel CONSTANT)
    Q_PROPERTY(QString wardrobeImportLabel READ wardrobeImportLabel CONSTANT)
    Q_PROPERTY(QString wardrobeNamePlaceholder READ wardrobeNamePlaceholder CONSTANT)
    Q_PROPERTY(QString wardrobeFolderPlaceholder READ wardrobeFolderPlaceholder CONSTANT)
    Q_PROPERTY(QString wardrobeOccasionPlaceholder READ wardrobeOccasionPlaceholder CONSTANT)
    Q_PROPERTY(QString wardrobeAssignOutfitLabel READ wardrobeAssignOutfitLabel CONSTANT)
    Q_PROPERTY(QString wardrobeOutfitsHeaderLabel READ wardrobeOutfitsHeaderLabel CONSTANT)
    Q_PROPERTY(QString wardrobeTryOnHeaderLabel READ wardrobeTryOnHeaderLabel CONSTANT)
    Q_PROPERTY(QString wardrobeTryOnActionLabel READ wardrobeTryOnActionLabel CONSTANT)
    Q_PROPERTY(QString wardrobeConsentLabel READ wardrobeConsentLabel CONSTANT)
    Q_PROPERTY(QString wardrobeTryOnRefusalLine READ wardrobeTryOnRefusalLine NOTIFY wardrobeChanged)
    Q_PROPERTY(QString wardrobeLockLabel READ wardrobeLockLabel CONSTANT)
    Q_PROPERTY(QString wardrobeLockedLabel READ wardrobeLockedLabel CONSTANT)
    Q_PROPERTY(QString rejectWarmLabel READ rejectWarmLabel CONSTANT)
    Q_PROPERTY(QString rejectFormalLabel READ rejectFormalLabel CONSTANT)
    Q_PROPERTY(QString rejectUncomfortableLabel READ rejectUncomfortableLabel CONSTANT)
    Q_PROPERTY(QString rejectSaveLaterLabel READ rejectSaveLaterLabel CONSTANT)
    Q_PROPERTY(bool coupleScopeEnabled READ coupleScopeEnabled WRITE setCoupleScopeEnabled NOTIFY wardrobeChanged)
    Q_PROPERTY(QString coupleModuleToggleLabel READ coupleModuleToggleLabel CONSTANT)
    Q_PROPERTY(QString coupleNotesPlaceholder READ coupleNotesPlaceholder CONSTANT)
    Q_PROPERTY(QString coupleSaveLabel READ coupleSaveLabel CONSTANT)

public:
    explicit PrepareViewModel(QObject *parent);
    explicit PrepareViewModel(ITripRepository *repository, QObject *parent = nullptr);

    static PrepareViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_repository; }

    void setPackItemStore(PackItemStore *store);
    PackItemStore *packItemStore() const { return m_packStore; }
    void setActiveTripId(const QString &tripId);
    QString activeTripId() const { return m_activeTripId; }

    TaskInboxService *taskInbox() const { return m_tasks; }
    DocumentVaultService *documentVault() const { return m_vault; }
    MedPlanService *medPlan() const { return m_meds; }
    WardrobeService *wardrobe() const { return m_wardrobe; }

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
    double checkedLimitKg() const;
    double carryOnLimitKg() const;
    QString checkedLimitLine() const;
    QString carryOnLimitLine() const;
    QString syncFromPackLabel() const { return QStringLiteral("Sync from Pack"); }
    QString minusLimitLabel() const { return QStringLiteral("-"); }
    QString plusLimitLabel() const { return QStringLiteral("+"); }

    Q_INVOKABLE void setCheckedLimitKg(double limitKg);
    Q_INVOKABLE void setCarryOnLimitKg(double limitKg);
    Q_INVOKABLE void syncLuggageFromPack();

    Q_INVOKABLE QString climateBadgeText(const QString &portName) const;
    Q_INVOKABLE QString climateTempLine(const QString &portName) const;
    Q_INVOKABLE QString climateAdvisoryText(const QString &portName) const;
    Q_INVOKABLE QStringList climateLayers(const QString &portName) const;

    QString nationality() const { return m_nationality; }
    QDate passportExpiry() const { return m_passportExpiry; }
    QString passportExpiryIso() const;
    QString travelerReadinessSummary() const { return m_travelerReadinessSummary; }
    QString travelerReadinessDetails() const { return m_travelerReadinessDetails; }
    QString entrySourceCitation() const;
    QString sourceCitationTitle() const { return QStringLiteral("Border guidance source"); }

    QString packTabLabel() const { return QStringLiteral("Pack"); }
    QString readinessTabLabel() const { return QStringLiteral("Readiness"); }
    QString tasksTabLabel() const { return QStringLiteral("Tasks"); }
    QString healthTabLabel() const { return QStringLiteral("Health"); }
    QString wardrobeTabLabel() const { return QStringLiteral("Wardrobe"); }

    Q_INVOKABLE void setPassportExpiry(const QDate &expiry);
    Q_INVOKABLE void setPassportExpiryIso(const QString &isoDate);
    Q_INVOKABLE void setNationality(const QString &nationality);

    void setProfilePersistenceEnabled(bool enabled);
    Q_INVOKABLE void loadSavedProfile();
    Q_INVOKABLE void saveProfile() const;

    // Tasks & Document Vault accessors & actions
    QVariantList taskItems() const;
    QVariantList taskFilterOptions() const;
    QString taskFilter() const;
    void setTaskFilter(const QString &filter);
    double taskDrainingRatio() const;
    QString taskProgressLine() const;
    QString tasksHeaderLabel() const { return QStringLiteral("Task Inbox"); }
    QString tasksEmptyLine() const { return QStringLiteral("No open tasks in this view."); }
    QString addTaskLabel() const { return QStringLiteral("Add task"); }
    QString taskTitlePlaceholder() const { return QStringLiteral("Task title"); }
    QString taskTravelerPlaceholder() const { return QStringLiteral("Traveler"); }
    QString taskDatePlaceholder() const { return QStringLiteral("Act by YYYY-MM-DD"); }
    QString dismissReasonPlaceholder() const { return QStringLiteral("Reason required to dismiss"); }
    QString completeActionLabel() const { return QStringLiteral("Done"); }
    QString snoozeActionLabel() const { return QStringLiteral("+3d"); }
    QString dismissActionLabel() const { return QStringLiteral("Dismiss"); }
    QString taskRefusalLine() const { return m_taskRefusalLine; }

    QVariantList vaultDocuments() const;
    QStringList docTypeChoices() const;
    QString vaultHeaderLabel() const { return QStringLiteral("Document Vault"); }
    QString vaultEmptyLine() const { return QStringLiteral("No traveler documents saved yet."); }
    QString addDocLabel() const { return QStringLiteral("Save document"); }
    QString docTravelerPlaceholder() const { return QStringLiteral("Traveler"); }
    QString docNatPlaceholder() const { return QStringLiteral("US"); }
    QString docNumberPlaceholder() const { return QStringLiteral("Document number"); }
    QString docExpiryPlaceholder() const { return QStringLiteral("Expires YYYY-MM-DD"); }
    QString removeActionLabel() const { return QStringLiteral("Remove"); }

    Q_INVOKABLE QString addInboxTask(const QString &title,
                                     const QString &traveler,
                                     const QString &actByIso);
    Q_INVOKABLE bool completeInboxTask(const QString &id);
    Q_INVOKABLE bool snoozeInboxTask(const QString &id);
    Q_INVOKABLE bool dismissInboxTask(const QString &id, const QString &reason);
    Q_INVOKABLE QString addVaultDocument(const QString &traveler,
                                         const QString &docType,
                                         const QString &nationality,
                                         const QString &number,
                                         const QString &expiresOnIso);
    Q_INVOKABLE bool removeVaultDocument(const QString &id);

    // Health & Medication accessors & actions
    QVariantList medItems() const;
    QVariantList medScheduleRows() const;
    QStringList medChecklistLines() const;
    QString medPrescriberLine() const;
    QString medHeaderLabel() const { return QStringLiteral("Medication Planner"); }
    QString medEmptyLine() const { return QStringLiteral("No medications saved on this device."); }
    QString medAddLabel() const { return QStringLiteral("Add medication"); }
    QString medNamePlaceholder() const { return QStringLiteral("Medication name"); }
    QString medDosePlaceholder() const { return QStringLiteral("Dose (50 mg)"); }
    QString medOnHandPlaceholder() const { return QStringLiteral("On hand"); }
    QString medCriticalLabel() const { return QStringLiteral("Interval-critical"); }
    QString medFridgeLabel() const { return QStringLiteral("Refrigerated"); }
    QString medSharpsLabel() const { return QStringLiteral("Sharps"); }
    QString medControlledLabel() const { return QStringLiteral("Customs letter"); }
    QString medScheduleHeaderLabel() const { return QStringLiteral("Ship-Clock Dosing"); }
    QString medChecklistHeaderLabel() const { return QStringLiteral("Safety Checklist"); }
    QString medEmergencyHeaderLabel() const { return QStringLiteral("Emergency Card"); }
    QString medExportLabel() const { return QStringLiteral("Export 1-page HTML"); }
    QString medExportStatusLine() const { return m_medExportStatusLine; }
    QString emergencyBloodType() const;
    QString emergencyAllergies() const;
    QString emergencyConditions() const;
    QString emergencyContact() const;
    bool emergencyShareTrip() const;
    QString emergencyBloodPlaceholder() const { return QStringLiteral("Blood type"); }
    QString emergencyAllergiesPlaceholder() const { return QStringLiteral("Allergies"); }
    QString emergencyConditionsPlaceholder() const { return QStringLiteral("Conditions"); }
    QString emergencyContactPlaceholder() const { return QStringLiteral("Emergency contact"); }
    QString emergencyShareLabel() const { return QStringLiteral("Share with trip companions"); }
    QString emergencySaveLabel() const { return QStringLiteral("Save emergency card"); }

    Q_INVOKABLE QString addMedItem(const QString &name,
                                   const QString &dose,
                                   int dailyDoses,
                                   int intervalHours,
                                   bool intervalCritical,
                                   int onHandCount,
                                   bool refrigerated,
                                   bool sharps,
                                   bool controlledSubstance);
    Q_INVOKABLE bool removeMedItem(const QString &id);
    Q_INVOKABLE void saveEmergencyCard(const QString &bloodType,
                                       const QString &allergies,
                                       const QString &conditions,
                                       const QString &emergencyContact,
                                       bool shareWithTripScope);
    Q_INVOKABLE bool exportMedPlanHtml(const QString &filePath = {});

    // Wardrobe accessors & actions
    QVariantList wardrobeItems() const;
    QVariantList outfitRows() const;
    QVariantList tryOnRows() const;
    QVariantList privateCoupleItems() const;
    QStringList formalityChoices() const;
    QStringList warmthChoices() const;
    QString wardrobeQuotaLine() const;
    double wardrobeQuotaRatio() const;
    QString wardrobeHeaderLabel() const { return QStringLiteral("Wardrobe & Outfits"); }
    QString wardrobeEmptyLine() const { return QStringLiteral("No garments in wardrobe yet."); }
    QString wardrobeAddLabel() const { return QStringLiteral("Add garment"); }
    QString wardrobeImportLabel() const { return QStringLiteral("Import folder"); }
    QString wardrobeNamePlaceholder() const { return QStringLiteral("Garment name"); }
    QString wardrobeFolderPlaceholder() const { return QStringLiteral("Photo folder path"); }
    QString wardrobeOccasionPlaceholder() const { return QStringLiteral("Occasion (2026-10-05 Dinner)"); }
    QString wardrobeAssignOutfitLabel() const { return QStringLiteral("Assign recommended outfit"); }
    QString wardrobeOutfitsHeaderLabel() const { return QStringLiteral("Occasion Outfits"); }
    QString wardrobeTryOnHeaderLabel() const { return QStringLiteral("Dad2023 Try-On Queue"); }
    QString wardrobeTryOnActionLabel() const { return QStringLiteral("Try on"); }
    QString wardrobeConsentLabel() const { return QStringLiteral("Likeness consent granted"); }
    QString wardrobeTryOnRefusalLine() const;
    QString wardrobeLockLabel() const { return QStringLiteral("Lock"); }
    QString wardrobeLockedLabel() const { return QStringLiteral("Locked"); }
    QString rejectWarmLabel() const { return QStringLiteral("Too warm"); }
    QString rejectFormalLabel() const { return QStringLiteral("Too formal"); }
    QString rejectUncomfortableLabel() const { return QStringLiteral("Uncomfortable"); }
    QString rejectSaveLaterLabel() const { return QStringLiteral("Save later"); }
    bool coupleScopeEnabled() const;
    void setCoupleScopeEnabled(bool enabled);
    QString coupleModuleToggleLabel() const { return QStringLiteral("Private couple module"); }
    QString coupleNotesPlaceholder() const { return QStringLiteral("Neckline or private fit notes"); }
    QString coupleSaveLabel() const { return QStringLiteral("Add private item"); }

    Q_INVOKABLE QString addWardrobeGarment(const QString &name,
                                           const QString &category,
                                           const QString &formality,
                                           const QString &warmth);
    Q_INVOKABLE bool removeWardrobeGarment(const QString &id);
    Q_INVOKABLE bool toggleWardrobeLock(const QString &id);
    Q_INVOKABLE int importWardrobeFolder(const QString &dirPath);
    Q_INVOKABLE bool assignRecommendedOutfit(const QString &dayIso,
                                             const QString &occasionLabel,
                                             const QString &formality);
    Q_INVOKABLE bool rejectWardrobeGarment(const QString &itemId, const QString &reason);
    Q_INVOKABLE bool queueWardrobeTryOn(const QString &itemId, bool consentGranted);
    Q_INVOKABLE QString addPrivateCoupleGarment(const QString &name,
                                                const QString &category,
                                                const QString &privateNote);

public slots:
    void refresh();

signals:
    void requirementsChanged();
    void readoutChanged();
    void profileChanged();
    void tasksChanged();
    void vaultChanged();
    void medPlanChanged();
    void wardrobeChanged();

private:
    void evaluate();
    void ensureReadouts();
    void syncProfileFromVault();
    void updateTravelerReadiness(const QDate &tripEnd, const QStringList &visitedCountries);
    int currentTripDayCount() const;
    QDate currentDepartureDate() const;
    QString formatWeight(double kg) const;
    static double clampedRatio(double weight, double limit);
    static bool nearLimit(double weight, double limit, bool over);

    ITripRepository *m_repository{nullptr};
    PackItemStore *m_packStore{nullptr};
    QString m_activeTripId;
    RequirementListModel *m_model{nullptr};
    PortListModel *m_ports{nullptr};
    QDate m_passportExpiry;
    QString m_nationality;
    QString m_travelerReadinessSummary;
    QString m_travelerReadinessDetails;
    QString m_taskRefusalLine;
    QString m_medExportStatusLine;
    bool m_metric{true};
    bool m_persistProfile{false};
    TripPlanner::LuggageBalanceCalculator *m_luggage{nullptr};
    PortClimateAdvisoryService *m_climate{nullptr};
    TaskInboxService *m_tasks{nullptr};
    DocumentVaultService *m_vault{nullptr};
    MedPlanService *m_meds{nullptr};
    WardrobeService *m_wardrobe{nullptr};
};
