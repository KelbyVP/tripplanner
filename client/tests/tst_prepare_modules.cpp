#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "PackItemStore.h"
#include "PackViewModel.h"
#include "fake/FakeTripRepository.h"
#include "prepare/DocumentVaultService.h"
#include "prepare/LuggageBalanceCalculator.h"
#include "prepare/MedPlanService.h"
#include "prepare/PrepareViewModel.h"
#include "prepare/TaskInboxService.h"
#include "prepare/WardrobeService.h"
#include "support/EscapeDays.h"

namespace {

DayRow makeDay(const QDate &date,
               const QString &kind,
               const QString &portName,
               const QString &country,
               std::optional<int> offsetMin = std::nullopt)
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    row.segmentTimeOffsetMin = offsetMin;
    return row;
}

} // namespace

class TstPrepareModules : public QObject
{
    Q_OBJECT

private slots:
    void cleanup();

    // 1. Pack offline recommender, locks, prohibited items, luggage sync & limits
    void packProhibitedItemsDetectionCoversAllNclHazards();
    void packOfflineRecommenderClimateOccasionAndLockPreservation();
    void packEphemeralFallbackAndServerItemLocking();
    void prepareSyncsLuggageFromPackAndPersistsBagLimits();

    // 2. TaskInboxService & DocumentVaultService
    void taskInboxLifecycleFiltersSnoozeDismissRefusalAndDrainingProgress();
    void documentVaultMasksNumbersSyncsWatchesAndFeedsPrepareReadiness();

    // 3. MedPlanService
    void medPlanSupplyShortfallChecklistTimeZoneShiftsAndHtmlExport();

    // 4. WardrobeService
    void wardrobeFolderImportOutfitsRejectLearningQuotaTryOnConsentAndCouplePrivacy();

    // 5. PrepareViewModel QML facade integration
    void prepareViewModelFacadeCoversTasksVaultMedsAndWardrobe();
};

void TstPrepareModules::cleanup()
{
    TripPlanner::LuggageBalanceCalculator::create(nullptr, nullptr)->resetBagsToDefaults();
}

void TstPrepareModules::packProhibitedItemsDetectionCoversAllNclHazards()
{
    PackViewModel vm(nullptr);
    QVERIFY(vm.prohibitedWarningLine().isEmpty());

    QVERIFY(vm.checkProhibitedItem(QStringLiteral("Travel clothes iron")));
    QVERIFY(!vm.prohibitedWarningLine().isEmpty());

    QVERIFY(vm.checkProhibitedItem(QStringLiteral("Compact Iron")));
    QVERIFY(vm.prohibitedWarningLine().contains(QStringLiteral("iron"), Qt::CaseInsensitive));

    // Hair curling/flat irons and iron supplements are allowed on NCL
    QVERIFY(!vm.checkProhibitedItem(QStringLiteral("Ceramic curling iron")));
    QVERIFY(vm.prohibitedWarningLine().isEmpty());
    QVERIFY(!vm.checkProhibitedItem(QStringLiteral("Hair flat iron")));
    QVERIFY(!vm.checkProhibitedItem(QStringLiteral("Daily iron supplement")));

    QVERIFY(vm.checkProhibitedItem(QStringLiteral("Handheld garment steamer")));
    QVERIFY(vm.prohibitedWarningLine().contains(QStringLiteral("steamer"), Qt::CaseInsensitive));

    QVERIFY(vm.checkProhibitedItem(QStringLiteral("Surge-protected power strip")));
    QVERIFY(vm.prohibitedWarningLine().contains(QStringLiteral("surge"), Qt::CaseInsensitive));

    QVERIFY(vm.checkProhibitedItem(QStringLiteral("Scented candle")));
    QVERIFY(vm.prohibitedWarningLine().contains(QStringLiteral("candle"), Qt::CaseInsensitive));

    QVERIFY(vm.checkProhibitedItem(QStringLiteral("Camera drone")));
    QVERIFY(vm.prohibitedWarningLine().contains(QStringLiteral("drone"), Qt::CaseInsensitive));

    QVERIFY(vm.checkProhibitedItem(QStringLiteral("Electric heating pad")));
    QVERIFY(vm.prohibitedWarningLine().contains(QStringLiteral("heating"), Qt::CaseInsensitive));

    // Clearing with a safe item resets warning
    QVERIFY(!vm.checkProhibitedItem(QStringLiteral("Merino cardigan")));
    QVERIFY(vm.prohibitedWarningLine().isEmpty());
    QVERIFY(!vm.checkProhibitedItem(QString()));
}

void TstPrepareModules::packOfflineRecommenderClimateOccasionAndLockPreservation()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    PackItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("pack.sqlite")));
    store.clear();

    FakeTripRepository repo;
    repo.setDayRows(tptest::escapeDays());
    Occasion gala;
    gala.name = QStringLiteral("Captain Formal Dinner");
    gala.kind = QStringLiteral("dining");
    repo.setOccasionRows({gala});

    PackViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    vm.setCustomStore(&store);
    vm.setActiveTripId(QStringLiteral("trp_escape"));

    // Empty before generating
    QVERIFY(vm.isEmpty());
    QCOMPARE(vm.emptyLine(), QStringLiteral("No plan on the server."));

    // Add one user custom item and generate offline plan
    vm.setSelectedCategory(QStringLiteral("electronics"));
    QCOMPARE(vm.selectedCategory(), QStringLiteral("electronics"));
    QVERIFY(!vm.categoryChoices().isEmpty());

    const QString cameraId = vm.addCustomItem(QStringLiteral("Mirrorless Camera"), vm.selectedCategory());
    QVERIFY(!cameraId.isEmpty());

    vm.generateOfflinePlan();
    QVERIFY(!vm.isEmpty());
    QVERIFY(vm.lines()->rowCount() >= 8);
    QVERIFY(vm.totalEstimatedWeightKg() > 3.0);
    QVERIFY(vm.estimatedWeightLine().endsWith(QStringLiteral(" kg est.")));
    QCOMPARE(vm.leaveOut()->rowCount(), 2);

    // Verify climate- and occasion-driven items exist
    QString rainShellId;
    QString unlockedGenId;
    bool sawFormal = false;
    bool sawWarm = false;
    for (int i = 0; i < vm.lines()->rowCount(); ++i) {
        const QModelIndex idx = vm.lines()->index(i, 0);
        const QString name = vm.lines()->data(idx, PackLineModel::NameRole).toString();
        const QString id = vm.lines()->data(idx, PackLineModel::ItemIdRole).toString();
        QVERIFY(!vm.lines()->data(idx, PackLineModel::CategoryRole).toString().isEmpty());
        QVERIFY(vm.lines()->data(idx, PackLineModel::IsCustomRole).toBool());
        QVERIFY(vm.lines()->data(idx, PackLineModel::WeightKgRole).toDouble() > 0.0);
        if (name.contains(QStringLiteral("Rain Shell")))
            rainShellId = id;
        else if (name.contains(QStringLiteral("Evening Outfit")))
            sawFormal = true;
        else if (name.contains(QStringLiteral("Windproof")))
            sawWarm = true;
        else if (id != cameraId && unlockedGenId.isEmpty())
            unlockedGenId = id;
    }
    QVERIFY(!rainShellId.isEmpty());
    QVERIFY(sawFormal);
    QVERIFY(sawWarm);
    QVERIFY(!unlockedGenId.isEmpty());

    // Lock the rain shell and mark it packed
    QVERIFY(!vm.isItemLocked(rainShellId));
    vm.toggleItemLocked(rainShellId);
    QVERIFY(vm.isItemLocked(rainShellId));
    vm.setPacked(rainShellId, true);

    // Verify lock persists in SQLite store
    PackItemStore reloaded;
    reloaded.setStoragePath(dir.filePath(QStringLiteral("pack.sqlite")));
    QVERIFY(reloaded.isLocked(rainShellId));

    // Regenerate offline plan: locked rain shell keeps its ID & packed state,
    // user's custom camera keeps its ID, while unlocked generated items get fresh IDs!
    vm.generateOfflinePlan();
    bool lockedSurvivedPacked = false;
    bool cameraSurvived = false;
    bool oldUnlockedReplaced = true;
    for (int i = 0; i < vm.lines()->rowCount(); ++i) {
        const QModelIndex idx = vm.lines()->index(i, 0);
        const QString id = vm.lines()->data(idx, PackLineModel::ItemIdRole).toString();
        if (id == rainShellId) {
            lockedSurvivedPacked = vm.lines()->data(idx, PackLineModel::PackedRole).toBool()
                && vm.lines()->data(idx, PackLineModel::LockedRole).toBool();
        }
        if (id == cameraId)
            cameraSurvived = true;
        if (id == unlockedGenId)
            oldUnlockedReplaced = false;
    }
    QVERIFY(lockedSurvivedPacked);
    QVERIFY(cameraSurvived);
    QVERIFY(oldUnlockedReplaced);

    // Unlocking works and persists
    vm.toggleItemLocked(rainShellId);
    QVERIFY(!vm.isItemLocked(rainShellId));

    // Chrome label pins
    QVERIFY(!vm.generatePlanLabel().isEmpty());
    QVERIFY(!vm.addCustomLabel().isEmpty());
    QVERIFY(!vm.customPlaceholderLabel().isEmpty());
    QVERIFY(!vm.lockItemLabel().isEmpty());
    QVERIFY(!vm.unlockItemLabel().isEmpty());
    QVERIFY(!vm.removeItemLabel().isEmpty());
}

void TstPrepareModules::packEphemeralFallbackAndServerItemLocking()
{
    // Ephemeral fallback with no trip days and no PackItemStore
    PackViewModel ephemeralVm(nullptr);
    ephemeralVm.generateOfflinePlan();
    QVERIFY(!ephemeralVm.isEmpty());
    QVERIFY(ephemeralVm.canEdit());
    const QString firstId = ephemeralVm.lines()
                                ->data(ephemeralVm.lines()->index(0, 0), PackLineModel::ItemIdRole)
                                .toString();
    ephemeralVm.setPacked(firstId, true);
    ephemeralVm.toggleItemLocked(firstId);
    QVERIFY(ephemeralVm.isItemLocked(firstId));
    ephemeralVm.generateOfflinePlan();
    QVERIFY(ephemeralVm.isItemLocked(firstId));
    ephemeralVm.removeCustomItem(firstId);

    // External server plan item lock persistence in PackItemStore
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    PackItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("ext_lock.sqlite")));
    store.clear();

    FakeTripRepository repo;
    QJsonObject line;
    line.insert(QStringLiteral("item_id"), QStringLiteral("srv_blazer"));
    line.insert(QStringLiteral("name"), QStringLiteral("Navy Blazer"));
    line.insert(QStringLiteral("category"), QStringLiteral("formal"));
    line.insert(QStringLiteral("decision"), QStringLiteral("include"));
    line.insert(QStringLiteral("weight_kg"), 0.95);
    QJsonObject plan;
    plan.insert(QStringLiteral("lines"), QJsonArray{line});
    repo.setPackingPlans(QJsonArray{plan});

    PackViewModel srvVm(nullptr);
    srvVm.setTripRepository(&repo);
    srvVm.setCustomStore(&store);
    QVERIFY(!srvVm.isItemLocked(QStringLiteral("srv_blazer")));
    srvVm.toggleItemLocked(QStringLiteral("srv_blazer"));
    QVERIFY(srvVm.isItemLocked(QStringLiteral("srv_blazer")));

    PackItemStore reloaded;
    reloaded.setStoragePath(dir.filePath(QStringLiteral("ext_lock.sqlite")));
    QVERIFY(reloaded.isLocked(QStringLiteral("srv_blazer")));
    reloaded.setLocked(QStringLiteral("srv_blazer"), false);
    QVERIFY(!reloaded.isLocked(QStringLiteral("srv_blazer")));
}

void TstPrepareModules::prepareSyncsLuggageFromPackAndPersistsBagLimits()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());

    PackItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("luggage_pack.sqlite")));
    store.clear();

    PackViewModel packVm(nullptr);
    packVm.setCustomStore(&store);
    packVm.setActiveTripId(QStringLiteral("trp_luggage"));
    packVm.addCustomItem(QStringLiteral("Passport Wallet"), QStringLiteral("essential")); // carry-on
    packVm.addCustomItem(QStringLiteral("Leather Boots"), QStringLiteral("shoes"));       // checked

    PrepareViewModel prepare(static_cast<ITripRepository *>(nullptr));
    prepare.setPackItemStore(&store);
    prepare.setActiveTripId(QStringLiteral("trp_luggage"));

    // Default untouched before sync: 3.5 kg checked, 2.0 kg carry-on
    QCOMPARE(prepare.checkedWeightLine(), QStringLiteral("3.5 kg"));
    QCOMPARE(prepare.carryOnWeightLine(), QStringLiteral("2.0 kg"));

    prepare.syncLuggageFromPack();
    // Shoes (0.85 kg) added to checked (3.5 + 0.85 = 4.35 -> "4.3 kg" or "4.4 kg"),
    // Essential (0.30 kg) added to carry-on (2.0 + 0.30 = 2.30 -> "2.3 kg")
    QCOMPARE(prepare.carryOnWeightLine(), QStringLiteral("2.3 kg"));
    QVERIFY(TripPlanner::LuggageBalanceCalculator::create(nullptr, nullptr)->checkedWeight() > 4.3);

    // Stepper limit persistence
    prepare.setProfilePersistenceEnabled(true);
    prepare.setCheckedLimitKg(25.0);
    prepare.setCarryOnLimitKg(12.0);
    QCOMPARE(prepare.checkedLimitKg(), 25.0);
    QCOMPARE(prepare.carryOnLimitKg(), 12.0);
    QCOMPARE(prepare.checkedLimitLine(), QStringLiteral("25.0 kg"));
    QCOMPARE(prepare.carryOnLimitLine(), QStringLiteral("12.0 kg"));

    TripPlanner::LuggageBalanceCalculator::create(nullptr, nullptr)->resetBagsToDefaults();
    QCOMPARE(prepare.checkedLimitKg(), 23.0);

    PrepareViewModel reader(static_cast<ITripRepository *>(nullptr));
    reader.loadSavedProfile();
    QCOMPARE(reader.checkedLimitKg(), 25.0);
    QCOMPARE(reader.carryOnLimitKg(), 12.0);
}

void TstPrepareModules::taskInboxLifecycleFiltersSnoozeDismissRefusalAndDrainingProgress()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString jsonPath = dir.filePath(QStringLiteral("tasks.json"));

    TaskInboxService inbox(jsonPath);
    inbox.setReferenceDate(QDate(2026, 9, 1));
    inbox.setActiveTraveler(QStringLiteral("Kelby"));
    inbox.setActiveTripId(QStringLiteral("trip_1"));

    // Works with 0 trips and refuses empty title
    QVERIFY(inbox.addTask(QStringLiteral("   ")).isEmpty());
    QCOMPARE(inbox.drainingProgressRatio(), 0.0);
    QCOMPARE(inbox.completionRatio(), 1.0);

    const QString overdueId = inbox.addTask(QStringLiteral("Renew global entry"),
                                            QStringLiteral("Kelby"),
                                            QStringLiteral("2026-08-25"));
    const QString urgentId = inbox.addTask(QStringLiteral("Print boarding pass"),
                                           QStringLiteral("Jill"),
                                           QStringLiteral("2026-09-05"),
                                           {},
                                           false,
                                           QStringLiteral("trip_1"));
    const QString calmWatchId = inbox.addTask(QStringLiteral("Annual insurance check"),
                                              QStringLiteral("Kelby"),
                                              QStringLiteral("2026-11-15"),
                                              {},
                                              true);

    QCOMPARE(inbox.taskById(overdueId).urgency, QStringLiteral("overdue"));
    QCOMPARE(inbox.taskById(overdueId).windowRatio, 0.0);
    QCOMPARE(inbox.taskById(urgentId).urgency, QStringLiteral("urgent"));
    QVERIFY(inbox.taskById(urgentId).windowRatio > 0.0 && inbox.taskById(urgentId).windowRatio < 1.0);
    QCOMPARE(inbox.taskById(calmWatchId).urgency, QStringLiteral("calm"));
    QCOMPARE(inbox.taskById(calmWatchId).windowRatio, 1.0);

    // Filters before completion
    QCOMPARE(inbox.filteredTasks(QStringLiteral("all")).size(), 3);
    QCOMPARE(inbox.filteredTasks(QStringLiteral("mine")).size(), 2);
    QCOMPARE(inbox.filteredTasks(QStringLiteral("trip")).size(), 1);
    QCOMPARE(inbox.filteredTasks(QStringLiteral("watches")).size(), 1);
    QCOMPARE(inbox.filteredTasks(QStringLiteral("confirmed")).size(), 0);
    QCOMPARE(inbox.drainingProgressRatio(), 1.0);

    // Snooze adds +3 days
    QVERIFY(inbox.snoozeTask(urgentId));
    QCOMPARE(inbox.taskById(urgentId).actByIso, QStringLiteral("2026-09-08"));
    QCOMPARE(inbox.taskById(urgentId).status, QStringLiteral("snoozed"));

    // Dismiss REFUSES empty reason!
    QVERIFY(!inbox.dismissTask(urgentId, QString()));
    QVERIFY(!inbox.dismissTask(urgentId, QStringLiteral("   ")));
    QCOMPARE(inbox.taskById(urgentId).status, QStringLiteral("snoozed"));

    // Dismiss succeeds with non-empty reason
    QVERIFY(inbox.dismissTask(urgentId, QStringLiteral("Checked in via airline app")));
    QCOMPARE(inbox.taskById(urgentId).status, QStringLiteral("dismissed"));
    QCOMPARE(inbox.taskById(urgentId).dismissReason, QStringLiteral("Checked in via airline app"));

    // Complete task
    QVERIFY(inbox.completeTask(overdueId));
    QCOMPARE(inbox.taskById(overdueId).status, QStringLiteral("done"));
    QCOMPARE(inbox.taskById(overdueId).confirmedIso, QStringLiteral("2026-09-01"));

    // Draining progress ratio dropped from 1.0 to 1/3
    QVERIFY(qAbs(inbox.drainingProgressRatio() - (1.0 / 3.0)) < 0.001);
    QVERIFY(qAbs(inbox.completionRatio() - (2.0 / 3.0)) < 0.001);
    QCOMPARE(inbox.filteredTasks(QStringLiteral("confirmed")).size(), 2);
    QCOMPARE(inbox.filteredTasks(QStringLiteral("all")).size(), 1);

    // Reload from disk proves atomic JsonFileStore persistence
    TaskInboxService reloaded(jsonPath);
    reloaded.setReferenceDate(QDate(2026, 9, 1));
    QCOMPARE(reloaded.tasks().size(), 3);
    QCOMPARE(reloaded.filteredTasks(QStringLiteral("confirmed")).size(), 2);
    QVERIFY(reloaded.removeTask(calmWatchId));
    QCOMPARE(reloaded.tasks().size(), 2);
}

void TstPrepareModules::documentVaultMasksNumbersSyncsWatchesAndFeedsPrepareReadiness()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString tasksFile = dir.filePath(QStringLiteral("vault_tasks.json"));
    const QString docsFile = dir.filePath(QStringLiteral("vault_docs.json"));

    TaskInboxService inbox(tasksFile);
    inbox.setReferenceDate(QDate(2026, 9, 1));

    DocumentVaultService vault(docsFile, &inbox);
    vault.setReferenceDate(QDate(2026, 9, 1));

    // Add two travelers' passports (with 0 trips, standing watches still sync!)
    const QString kelbyDoc = vault.addDocument(QStringLiteral("Kelby"),
                                               QStringLiteral("passport"),
                                               QStringLiteral("us"),
                                               QStringLiteral("543219876"),
                                               QStringLiteral("2029-06-15"));
    const QString jillDoc = vault.addDocument(QStringLiteral("Jill"),
                                              QStringLiteral("passport"),
                                              QStringLiteral("CA"),
                                              QStringLiteral("12345678"),
                                              QStringLiteral("2027-02-01"));
    const QString visaDoc = vault.addDocument(QStringLiteral("Kelby"),
                                              QStringLiteral("visa"),
                                              QStringLiteral("US"),
                                              QStringLiteral("9988"),
                                              QStringLiteral("2028-01-10"));

    QVERIFY(!kelbyDoc.isEmpty());
    QVERIFY(!jillDoc.isEmpty());
    QVERIFY(!visaDoc.isEmpty());

    // Number masking preserves only last 4 digits
    QCOMPARE(vault.documentById(kelbyDoc).numberMasked.right(4), QStringLiteral("9876"));
    QVERIFY(!vault.documentById(kelbyDoc).numberMasked.contains(QStringLiteral("54321")));
    QCOMPARE(vault.documentById(kelbyDoc).watchRuleLine, QStringLiteral("365d / 180d"));
    QCOMPARE(vault.documentById(kelbyDoc).sourceCitation,
             DocumentVaultService::defaultSourceCitation());

    // 3 documents * 2 horizons (365d and 180d) = 6 standing watches in TaskInboxService!
    const QVector<PrepareTaskItem> watches = inbox.filteredTasks(QStringLiteral("watches"));
    QCOMPARE(watches.size(), 6);

    // Verify exact 365d and 180d horizon dates for Kelby's passport (2029-06-15)
    const PrepareTaskItem w365 = inbox.taskById(QStringLiteral("watch_") + kelbyDoc + QStringLiteral("_365d"));
    const PrepareTaskItem w180 = inbox.taskById(QStringLiteral("watch_") + kelbyDoc + QStringLiteral("_180d"));
    QCOMPARE(w365.actByIso, QDate(2029, 6, 15).addDays(-365).toString(Qt::ISODate));
    QCOMPARE(w180.actByIso, QDate(2029, 6, 15).addDays(-180).toString(Qt::ISODate));

    // Confirm document updates timestamp
    QVERIFY(vault.confirmDocument(kelbyDoc, QDate(2026, 9, 10)));
    QCOMPARE(vault.documentById(kelbyDoc).confirmedOnIso, QStringLiteral("2026-09-10"));

    // Removing visa document cleans up its two standing watches
    QVERIFY(vault.removeDocument(visaDoc));
    QCOMPARE(inbox.filteredTasks(QStringLiteral("watches")).size(), 4);

    // Feed into PrepareViewModel with Escape itinerary (ends 2026-10-12 -> 6-month rule 2027-04-12)
    // Kelby (2029-06-15) passes ✓; Jill (2027-02-01) needs action ⚠!
    FakeTripRepository repo;
    repo.setDayRows(tptest::escapeDays());
    PrepareViewModel prepare(&repo);
    prepare.documentVault()->addDocument(QStringLiteral("Kelby"),
                                         QStringLiteral("passport"),
                                         QStringLiteral("US"),
                                         QStringLiteral("543219876"),
                                         QStringLiteral("2029-06-15"));
    prepare.documentVault()->addDocument(QStringLiteral("Jill"),
                                         QStringLiteral("passport"),
                                         QStringLiteral("CA"),
                                         QStringLiteral("12345678"),
                                         QStringLiteral("2027-02-01"));

    QCOMPARE(prepare.nationality(), QStringLiteral("US"));
    QCOMPARE(prepare.passportExpiryIso(), QStringLiteral("2029-06-15"));
    QVERIFY(prepare.travelerReadinessSummary().contains(QStringLiteral("Kelby")));
    QVERIFY(prepare.travelerReadinessSummary().contains(QStringLiteral("Jill")));
    QVERIFY(prepare.travelerReadinessSummary().contains(QString::fromUtf8("\xE2\x9C\x93")));
    QVERIFY(prepare.travelerReadinessSummary().contains(QString::fromUtf8("\xE2\x9A\xA0")));
    QVERIFY(prepare.travelerReadinessDetails().contains(QStringLiteral("observed 2026-09")));
    QCOMPARE(prepare.entrySourceCitation(), DocumentVaultService::defaultSourceCitation());
}

void TstPrepareModules::medPlanSupplyShortfallChecklistTimeZoneShiftsAndHtmlExport()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString medsPath = dir.filePath(QStringLiteral("med_plans.json"));
    const QString htmlPath = dir.filePath(QStringLiteral("schedule.html"));

    MedPlanService meds(medsPath);
    meds.setReferenceDate(QDate(2026, 9, 20));

    // 1) Interval-critical medication with shortfall & refrigeration + sharps
    const QString insulinId = meds.addMedication(QStringLiteral("Basal Insulin"),
                                                 QStringLiteral("12 units"),
                                                 2,   // 2 doses/day
                                                 12,  // every 12h
                                                 true,
                                                 20,  // on hand
                                                 14,  // 14d refill lead
                                                 true,
                                                 true,
                                                 false);
    // 2) Non-critical controlled medication with sufficient supply
    const QString sleepMedId = meds.addMedication(QStringLiteral("Evening Aid <5mg>"),
                                                  QStringLiteral("5 mg"),
                                                  1,
                                                  24,
                                                  false,
                                                  40,
                                                  7,
                                                  false,
                                                  false,
                                                  true);

    QVERIFY(!insulinId.isEmpty());
    QVERIFY(!sleepMedId.isEmpty());

    // Required supply for 10-day trip: (10 + 3 delay margin) * 2 = 26 doses; onHand 20 -> shortfall 6
    QCOMPARE(MedPlanService::requiredSupply(10, 2), 26);
    QCOMPARE(meds.requiredSupplyFor(insulinId, 10), 26);
    QCOMPARE(meds.shortfallFor(insulinId, 10), 6);
    QCOMPARE(meds.shortfallFor(sleepMedId, 10), 0);
    QVERIFY(meds.refillAlertFor(sleepMedId, 10, QDate(2026, 9, 28)).isEmpty());

    // Departure 2026-09-28 with 14d lead -> order-by 2026-09-14 has passed on 2026-09-20!
    const QString passedAlert = meds.refillAlertFor(insulinId, 10, QDate(2026, 9, 28));
    QVERIFY(passedAlert.contains(QStringLiteral("Short 6 doses")));
    QVERIFY(passedAlert.contains(QStringLiteral("passed")));

    // Departure 2026-10-20 -> order-by in future
    const QString futureAlert = meds.refillAlertFor(insulinId, 10, QDate(2026, 10, 20));
    QVERIFY(futureAlert.contains(QStringLiteral("order refill by")));

    // Checklist lines cover carry-on, refrigeration, sharps, and customs letter
    const QStringList checks = meds.checklistLines();
    QCOMPARE(checks.size(), 4);

    // Ship-clock time-zone transitions across transatlantic crossing (-240 -> -180 -> 0)
    const QVector<DayRow> days = {
        makeDay(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada"), -240),
        makeDay(QDate(2026, 9, 29), QStringLiteral("sea"), QString(), QString(), -240),
        makeDay(QDate(2026, 9, 30), QStringLiteral("sea"), QString(), QString(), -180),
        makeDay(QDate(2026, 10, 1), QStringLiteral("port"), QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal"), 0)
    };
    meds.setItineraryDays(days);

    const QVector<MedDosingTransition> schedule = meds.buildDosingSchedule();
    // Day 0 baseline (2 meds) + Day 2 shift +60m (2 meds) + Day 3 shift +180m (2 meds) = 6 rows
    QCOMPARE(schedule.size(), 6);

    bool sawCriticalConflictWithPrescriberLine = false;
    bool sawShiftedNonCritical = false;
    for (const MedDosingTransition &tr : schedule) {
        if (tr.medId == insulinId && tr.deltaMinutes > 0) {
            QVERIFY(tr.conflictFlag);
            QCOMPARE(tr.advisoryLine, QStringLiteral("Confirm any change with your prescriber."));
            sawCriticalConflictWithPrescriberLine = true;
        }
        if (tr.medId == sleepMedId && tr.deltaMinutes > 0) {
            QVERIFY(!tr.conflictFlag);
            QVERIFY(tr.scheduleLine.contains(QStringLiteral("Clock shift")));
            sawShiftedNonCritical = true;
        }
    }
    QVERIFY(sawCriticalConflictWithPrescriberLine);
    QVERIFY(sawShiftedNonCritical);

    // Emergency card + HTML export
    EmergencyCard card;
    card.bloodType = QStringLiteral("O+");
    card.allergies = QStringLiteral("Penicillin & Sulfa");
    card.conditions = QStringLiteral("Type 1 Diabetes");
    card.emergencyContact = QStringLiteral("Jill +1-555-0100");
    card.shareWithTripScope = true;
    meds.setEmergencyCard(card);

    QVERIFY(!meds.exportScheduleHtml(QString()));
    QVERIFY(meds.exportScheduleHtml(htmlPath));

    QFile htmlFile(htmlPath);
    QVERIFY(htmlFile.open(QIODevice::ReadOnly));
    const QString html = QString::fromUtf8(htmlFile.readAll());
    QVERIFY(html.contains(QStringLiteral("Confirm any change with your prescriber.")));
    QVERIFY(html.contains(QStringLiteral("Basal Insulin")));
    QVERIFY(html.contains(QStringLiteral("Evening Aid &lt;5mg&gt;")));
    QVERIFY(html.contains(QStringLiteral("Penicillin &amp; Sulfa")));
    QVERIFY(html.contains(QStringLiteral("Shared with trip companions")));

    // Reload proves persistence
    MedPlanService reloaded(medsPath);
    QCOMPARE(reloaded.medications().size(), 2);
    QCOMPARE(reloaded.emergencyCard().bloodType, QStringLiteral("O+"));
    QVERIFY(reloaded.emergencyCard().shareWithTripScope);
    QVERIFY(reloaded.removeMedication(sleepMedId));
    QCOMPARE(reloaded.medications().size(), 1);
}

void TstPrepareModules::wardrobeFolderImportOutfitsRejectLearningQuotaTryOnConsentAndCouplePrivacy()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString storeFile = dir.filePath(QStringLiteral("wardrobe.json"));
    const QString photosDir = dir.filePath(QStringLiteral("photos"));
    QVERIFY(QDir().mkpath(photosDir));

    // Create dummy garment image files + one non-image file
    const QStringList photoNames = {
        QStringLiteral("navy_dinner_blazer.jpg"),
        QStringLiteral("linen_resort_polo.png"),
        QStringLiteral("rain_deck_jacket.webp"),
        QStringLiteral("walking_loafers.jpeg"),
        QStringLiteral("ignore_readme.txt")
    };
    for (const QString &fn : photoNames) {
        QFile f(photosDir + QLatin1Char('/') + fn);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("img");
    }

    WardrobeService wardrobe(storeFile);
    QCOMPARE(wardrobe.importFolder(photosDir), 4);
    // Re-importing same folder is idempotent
    QCOMPARE(wardrobe.importFolder(photosDir), 0);
    QCOMPARE(wardrobe.publicSafeItems().size(), 4);

    // Quota engine recognizes casual + smart + formal balance across the 4 imported garments
    QVERIFY(wardrobe.quotaSummaryLine().contains(QStringLiteral("balanced")));
    QCOMPARE(wardrobe.quotaFeasibilityRatio(), 1.0);

    // Add two competing smart tops (one warm, one cool) to test reject-reason preference learning
    const QString warmSweater = wardrobe.addItem(QStringLiteral("Cashmere Sweater"),
                                                 QStringLiteral("top"),
                                                 QStringLiteral("smart"),
                                                 QStringLiteral("warm"));
    const QString coolShirt = wardrobe.addItem(QStringLiteral("Crisp Poplin Shirt"),
                                               QStringLiteral("top"),
                                               QStringLiteral("smart"),
                                               QStringLiteral("cool"));

    const double warmBefore = wardrobe.itemPreferenceWeight(warmSweater);
    const double coolBefore = wardrobe.itemPreferenceWeight(coolShirt);
    QVERIFY(wardrobe.recordRejectReason(warmSweater, QStringLiteral("too_warm")));
    QVERIFY(wardrobe.recordRejectReason(warmSweater, QStringLiteral("too_formal")));
    QVERIFY(wardrobe.recordRejectReason(warmSweater, QStringLiteral("uncomfortable")));
    QVERIFY(wardrobe.recordRejectReason(coolShirt, QStringLiteral("save_for_later")));
    QVERIFY(!wardrobe.recordRejectReason(warmSweater, QStringLiteral("invalid_reason")));

    QVERIFY(wardrobe.warmthBias() < 0.0);
    QVERIFY(wardrobe.formalityBias() < 0.0);
    QCOMPARE(wardrobe.rejectReasonCount(QStringLiteral("too_warm")), 1);
    QVERIFY(wardrobe.itemPreferenceWeight(warmSweater) < warmBefore - 2.5);
    // Negative warmthBias boosts cool garments relative to warm ones
    QVERIFY(wardrobe.itemPreferenceWeight(coolShirt) > wardrobe.itemPreferenceWeight(warmSweater));
    Q_UNUSED(coolBefore);

    // Outfit assignment preserves locked garment on re-assignment
    QVERIFY(wardrobe.setItemLocked(coolShirt, true));
    QVERIFY(wardrobe.isItemLocked(coolShirt));
    QVERIFY(wardrobe.assignOutfit(QStringLiteral("2026-10-06"),
                                  QStringLiteral("Specialty Dinner"),
                                  {coolShirt}));
    const QString firstImported = wardrobe.publicSafeItems().first().id;
    QVERIFY(wardrobe.assignOutfit(QStringLiteral("2026-10-06"),
                                  QStringLiteral("Specialty Dinner"),
                                  {firstImported}));
    const WardrobeOutfit assigned = wardrobe.outfitFor(QStringLiteral("2026-10-06"),
                                                       QStringLiteral("Specialty Dinner"));
    QVERIFY(assigned.itemIds.contains(coolShirt));
    QVERIFY(assigned.itemIds.contains(firstImported));

    // Dad2023 Try-On enforces likeness consent before queueing!
    QVERIFY(!wardrobe.requestTryOn(QStringLiteral("nonexistent"), true));
    QVERIFY(!wardrobe.requestTryOn(coolShirt, false));
    QVERIFY(!wardrobe.tryOnRefusalLine().isEmpty());
    QVERIFY(wardrobe.tryOnRows().isEmpty());

    QVERIFY(wardrobe.requestTryOn(coolShirt, true));
    QVERIFY(wardrobe.tryOnRefusalLine().isEmpty());
    QCOMPARE(wardrobe.tryOnRows().size(), 1);
    QCOMPARE(wardrobe.tryOnRows().first().status, QStringLiteral("queued"));
    QVERIFY(wardrobe.tryOnRows().first().statusLine.contains(QStringLiteral("dad2023"), Qt::CaseInsensitive));

    // Private Couple Module: hidden/disabled by default, refuses writes while disabled
    QVERIFY(!wardrobe.coupleScopeEnabled());
    QVERIFY(wardrobe.addPrivateCoupleItem(QStringLiteral("Silk Slip"),
                                          QStringLiteral("evening"),
                                          QStringLiteral("Deep V neckline")).isEmpty());
    QVERIFY(wardrobe.privateCoupleItems().isEmpty());

    // Enable couple module and add private item
    wardrobe.setCoupleScopeEnabled(true);
    QVERIFY(wardrobe.coupleScopeEnabled());
    const int publicCountBefore = wardrobe.publicSafeItems().size();
    const QString privateId = wardrobe.addPrivateCoupleItem(QStringLiteral("Silk Slip"),
                                                            QStringLiteral("evening"),
                                                            QStringLiteral("Deep V neckline - couple dinner"));
    QVERIFY(!privateId.isEmpty());
    QCOMPARE(wardrobe.privateCoupleItems().size(), 1);
    QCOMPARE(wardrobe.visibleItems().size(), publicCountBefore + 1);

    // STRICT INVARIANT: publicSafeItems() NEVER includes privateCoupleOnly items even when enabled!
    QCOMPARE(wardrobe.publicSafeItems().size(), publicCountBefore);
    for (const WardrobeItem &pub : wardrobe.publicSafeItems()) {
        QVERIFY(!pub.privateCoupleOnly);
        QVERIFY(pub.id != privateId);
    }

    // Disabling couple module hides private items from visibleItems() & privateCoupleItems() too
    wardrobe.setCoupleScopeEnabled(false);
    QVERIFY(wardrobe.privateCoupleItems().isEmpty());
    QCOMPARE(wardrobe.visibleItems().size(), publicCountBefore);

    // Reload from disk verifies full durability
    wardrobe.setCoupleScopeEnabled(true);
    WardrobeService reloaded(storeFile);
    QVERIFY(reloaded.coupleScopeEnabled());
    QCOMPARE(reloaded.publicSafeItems().size(), publicCountBefore);
    QCOMPARE(reloaded.privateCoupleItems().size(), 1);
    QCOMPARE(reloaded.tryOnRows().size(), 1);
    QCOMPARE(reloaded.outfits().size(), 1);
}

void TstPrepareModules::prepareViewModelFacadeCoversTasksVaultMedsAndWardrobe()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    FakeTripRepository repo;
    repo.setDayRows({
        makeDay(QDate(2026, 10, 1), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada"), -240),
        makeDay(QDate(2026, 10, 2), QStringLiteral("port"), QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal"), 0),
    });

    PrepareViewModel vm(&repo);
    vm.setActiveTripId(QStringLiteral("trip_facade"));

    // Sub-tab labels
    QCOMPARE(vm.packTabLabel(), QStringLiteral("Pack"));
    QCOMPARE(vm.readinessTabLabel(), QStringLiteral("Readiness"));
    QCOMPARE(vm.tasksTabLabel(), QStringLiteral("Tasks"));
    QCOMPARE(vm.healthTabLabel(), QStringLiteral("Health"));
    QCOMPARE(vm.wardrobeTabLabel(), QStringLiteral("Wardrobe"));

    // Tasks & Vault via facade
    const QString tid = vm.addInboxTask(QStringLiteral("Book port shuttle"),
                                        QStringLiteral("Kelby"),
                                        QStringLiteral("2026-09-25"));
    QVERIFY(!tid.isEmpty());
    QCOMPARE(vm.taskItems().size(), 1);
    QCOMPARE(vm.taskFilterOptions().size(), 5);
    vm.setTaskFilter(QStringLiteral("trip"));
    QCOMPARE(vm.taskFilter(), QStringLiteral("trip"));
    QCOMPARE(vm.taskItems().size(), 1);
    QVERIFY(!vm.dismissInboxTask(tid, QString()));
    QVERIFY(!vm.taskRefusalLine().isEmpty());
    QVERIFY(vm.snoozeInboxTask(tid));
    QVERIFY(vm.dismissInboxTask(tid, QStringLiteral("Shuttle included")));
    QVERIFY(vm.taskRefusalLine().isEmpty());

    const QString tid2 = vm.addInboxTask(QStringLiteral("Confirm hotel"), QStringLiteral("Kelby"), {});
    QVERIFY(vm.completeInboxTask(tid2));
    QVERIFY(!vm.taskProgressLine().isEmpty());

    const QString did = vm.addVaultDocument(QStringLiteral("Kelby"),
                                            QStringLiteral("passport"),
                                            QStringLiteral("US"),
                                            QStringLiteral("11223344"),
                                            QStringLiteral("2030-01-01"));
    QVERIFY(!did.isEmpty());
    QCOMPARE(vm.vaultDocuments().size(), 1);
    QCOMPARE(vm.docTypeChoices().size(), 4);
    QVERIFY(vm.removeVaultDocument(did));
    QCOMPARE(vm.vaultDocuments().size(), 0);

    // Health & Meds via facade
    const QString mid = vm.addMedItem(QStringLiteral("Thyroid Tab"),
                                      QStringLiteral("50 mcg"),
                                      1, 24, true, 5,
                                      false, false, true);
    QVERIFY(!mid.isEmpty());
    QCOMPARE(vm.medItems().size(), 1);
    QVERIFY(!vm.medScheduleRows().isEmpty());
    QVERIFY(!vm.medChecklistLines().isEmpty());
    QCOMPARE(vm.medPrescriberLine(), QStringLiteral("Confirm any change with your prescriber."));

    vm.saveEmergencyCard(QStringLiteral("A-"),
                         QStringLiteral("None"),
                         QStringLiteral("Hypothyroid"),
                         QStringLiteral("Partner 555-0199"),
                         false);
    QCOMPARE(vm.emergencyBloodType(), QStringLiteral("A-"));
    QVERIFY(!vm.emergencyShareTrip());
    const QString htmlOut = dir.filePath(QStringLiteral("vm_meds.html"));
    QVERIFY(vm.exportMedPlanHtml(htmlOut));
    QVERIFY(QFile::exists(htmlOut));
    QVERIFY(!vm.medExportStatusLine().isEmpty());
    QVERIFY(vm.removeMedItem(mid));

    // Wardrobe via facade
    const QString wid = vm.addWardrobeGarment(QStringLiteral("Linen Blazer"),
                                              QStringLiteral("outerwear"),
                                              QStringLiteral("smart"),
                                              QStringLiteral("mild"));
    QVERIFY(!wid.isEmpty());
    QCOMPARE(vm.wardrobeItems().size(), 1);
    QVERIFY(vm.toggleWardrobeLock(wid));
    QVERIFY(vm.rejectWardrobeGarment(wid, QStringLiteral("save_for_later")));
    QVERIFY(vm.assignRecommendedOutfit(QStringLiteral("2026-10-01"),
                                       QStringLiteral("Welcome Dinner"),
                                       QStringLiteral("smart")));
    QCOMPARE(vm.outfitRows().size(), 1);
    QVERIFY(!vm.queueWardrobeTryOn(wid, false));
    QVERIFY(!vm.wardrobeTryOnRefusalLine().isEmpty());
    QVERIFY(vm.queueWardrobeTryOn(wid, true));
    QCOMPARE(vm.tryOnRows().size(), 1);

    vm.setCoupleScopeEnabled(true);
    QVERIFY(vm.coupleScopeEnabled());
    const QString pid = vm.addPrivateCoupleGarment(QStringLiteral("Evening Silk"),
                                                   QStringLiteral("evening"),
                                                   QStringLiteral("Halter cut"));
    QVERIFY(!pid.isEmpty());
    QCOMPARE(vm.privateCoupleItems().size(), 1);
    // Public wardrobe list still has only the 1 public garment!
    QCOMPARE(vm.wardrobeItems().size(), 1);
    QVERIFY(vm.removeWardrobeGarment(wid));
}

QTEST_MAIN(TstPrepareModules)
#include "tst_prepare_modules.moc"
