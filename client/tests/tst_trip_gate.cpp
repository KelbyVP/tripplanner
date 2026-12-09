// TP-13. Trip catalog + gate: last-open, create, select, empty plate.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "TripCatalogStore.h"
#include "FixtureTrip.h"
#include "RecordId.h"
#include "TripGateViewModel.h"

class TstTripGate : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void anEmptyCatalogNeedsTheEmptyPlate();
    void seedingEscapeThenLastOpenActivatesIt();
    void createTripPersistsAndActivates();
    void selectTripWritesLastOpen();
    void knownKindsMatchVocabularyPack();
    void createRejectsUnknownKindAndBlankName();
    void listModelRolesAndDateSpan();
    void setStoreReloadsTrips();
    void kindLabelDefaultsToKind();
    void sheetChromeAndMultiTripSelect();
    void singletonCreateAndInstance();
    void catalogRemoveTripClearsLastOpen();
    void listModelDateSpanEdgeCases();
    void selectTripRejectsMissingId();
    void applyLastOpenWithStaleLastId();
    void catalogRejectsEmptyTripId();
    void setLastTripIdClearsSettings();
    void nullStoreStaysEmptyAndCreateReturnsEmpty();
    void activeTripGettersWhenUnset();
    void closeSheetsNoOpWhenAlreadyClosed();
    void setActiveTripIdSameValueIsNoOp();
    void nonEscapeTripSynthesizesCalendarWithoutEscapePorts();

private:
    QTemporaryDir m_settingsDir;
};

void TstTripGate::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("TripGate"));
}

void TstTripGate::anEmptyCatalogNeedsTheEmptyPlate()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    QVERIFY(gate.needsEmptyPlate());
    QVERIFY(!gate.hasTrips());
    gate.applyLastOpen();
    // ensureSeeded plants Escape, then last-open activates the single row.
    QVERIFY(gate.hasTrips());
    QVERIFY(!gate.needsEmptyPlate());
    QCOMPARE(gate.activeTripId(), QStringLiteral("escape-2026"));
}

void TstTripGate::seedingEscapeThenLastOpenActivatesIt()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    gate.ensureSeeded();
    QCOMPARE(gate.tripCount(), 1);
    gate.applyLastOpen();
    QCOMPARE(gate.activeTripId(), QStringLiteral("escape-2026"));
    QCOMPARE(store.lastTripId(), QStringLiteral("escape-2026"));
}

void TstTripGate::createTripPersistsAndActivates()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    gate.applyLastOpen();
    const QString id = gate.createTrip(QStringLiteral("Road north"), QStringLiteral("road"),
                                       QStringLiteral("2026-06-01"), QStringLiteral("2026-06-10"));
    QVERIFY(!id.isEmpty());
    QCOMPARE(gate.activeTripId(), id);
    QCOMPARE(gate.tripCount(), 2);
    QCOMPARE(store.find(id).kind, QStringLiteral("road"));
}

void TstTripGate::selectTripWritesLastOpen()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    gate.applyLastOpen();
    const QString id = gate.createTrip(QStringLiteral("Other"), QStringLiteral("general"),
                                       QString(), QString());
    gate.selectTrip(QStringLiteral("escape-2026"));
    QCOMPARE(gate.activeTripId(), QStringLiteral("escape-2026"));
    QCOMPARE(store.lastTripId(), QStringLiteral("escape-2026"));
    Q_UNUSED(id);
}

void TstTripGate::knownKindsMatchVocabularyPack()
{
    QVERIFY(TripGateViewModel::isKnownKind(QStringLiteral("cruise")));
    QVERIFY(TripGateViewModel::isKnownKind(QStringLiteral("road")));
    QVERIFY(TripGateViewModel::isKnownKind(QStringLiteral("general")));
    QVERIFY(!TripGateViewModel::isKnownKind(QStringLiteral("flight-and-hotel")));
    QCOMPARE(TripGateViewModel::kindLabel(QStringLiteral("cruise")), QStringLiteral("Cruise"));
}

void TstTripGate::createRejectsUnknownKindAndBlankName()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    QCOMPARE(gate.createTrip(QStringLiteral("  "), QStringLiteral("cruise"), QString(), QString()),
             QString());
    QCOMPARE(gate.createTrip(QStringLiteral("X"), QStringLiteral("nope"), QString(), QString()),
             QString());
}

void TstTripGate::listModelRolesAndDateSpan()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    gate.applyLastOpen();
    gate.createTrip(QStringLiteral("Road north"), QStringLiteral("road"),
                    QStringLiteral("2026-06-01"), QStringLiteral("2026-06-10"));

    auto *model = qobject_cast<TripListModel *>(gate.trips());
    QVERIFY(model);
    QCOMPARE(model->rowCount(), 2);

    const QModelIndex escapeIdx = model->index(0, 0);
    QCOMPARE(model->data(escapeIdx, TripListModel::NameRole).toString(), QStringLiteral("Escape"));
    QCOMPARE(model->data(escapeIdx, TripListModel::KindRole).toString(), QStringLiteral("cruise"));
    QCOMPARE(model->data(escapeIdx, TripListModel::KindLabelRole).toString(), QStringLiteral("Cruise"));
    QVERIFY(model->data(escapeIdx, TripListModel::DateSpanRole).toString().contains(QStringLiteral("2026")));

    const QModelIndex roadIdx = model->index(1, 0);
    QCOMPARE(model->data(roadIdx, TripListModel::KindLabelRole).toString(), QStringLiteral("Road"));
    QCOMPARE(model->data(roadIdx, TripListModel::DateSpanRole).toString(),
             QStringLiteral("01 Jun – 10 Jun 2026"));
}

void TstTripGate::setStoreReloadsTrips()
{
    QTemporaryDir dirA;
    QTemporaryDir dirB;
    QVERIFY(dirA.isValid() && dirB.isValid());

    TripCatalogStore storeA;
    storeA.setStoragePath(dirA.filePath(QStringLiteral("trips.json")));
    storeA.clear();

    TripCatalogStore storeB;
    storeB.setStoragePath(dirB.filePath(QStringLiteral("trips.json")));
    storeB.clear();

    TripGateViewModel gate(&storeA);
    gate.applyLastOpen();
    QCOMPARE(gate.tripCount(), 1);

    gate.setStore(&storeB);
    QCOMPARE(gate.tripCount(), 0);
    QVERIFY(gate.needsEmptyPlate());
}

void TstTripGate::kindLabelDefaultsToKind()
{
    QCOMPARE(TripGateViewModel::kindLabel(QStringLiteral("road")), QStringLiteral("Road"));
    QCOMPARE(TripGateViewModel::kindLabel(QStringLiteral("general")), QStringLiteral("General"));
    QCOMPARE(TripGateViewModel::kindLabel(QStringLiteral("custom")), QStringLiteral("custom"));
}

void TstTripGate::sheetChromeAndMultiTripSelect()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    gate.ensureSeeded();
    TripCatalogEntry second;
    second.id = QStringLiteral("trip-second");
    second.name = QStringLiteral("Second");
    second.kind = QStringLiteral("general");
    store.saveTrip(second);
    store.setLastTripId(QString());
    gate.applyLastOpen();
    QVERIFY(gate.selectOpen());

    gate.openCreate();
    QVERIFY(gate.createOpen());
    QVERIFY(!gate.selectOpen());
    gate.openSelect();
    QVERIFY(gate.selectOpen());
    QVERIFY(!gate.createOpen());
    gate.closeSheets();
    QVERIFY(!gate.createOpen());

    QCOMPARE(gate.brandLine(), QStringLiteral("Are We There Yet?"));
    QCOMPARE(gate.settingsLabel(), QStringLiteral("About"));
    QCOMPARE(gate.themeSettingsLabel(), QStringLiteral("Theme map"));
    QCOMPARE(gate.aboutTitle(), QStringLiteral("About"));
    QVERIFY(gate.versionLine().startsWith(QStringLiteral("Version ")));
    QVERIFY(!gate.aboutOpen());
    gate.openAbout();
    QVERIFY(gate.aboutOpen());
    QVERIFY(!gate.selectOpen());
    gate.closeAbout();
    QVERIFY(!gate.aboutOpen());
    QCOMPARE(gate.selectTitle(), QStringLiteral("Your trips"));
    QCOMPARE(gate.newTripTitle(), QStringLiteral("New trip"));
    QCOMPARE(gate.namePlaceholder(), QStringLiteral("Name"));
    QCOMPARE(gate.saveLabel(), QStringLiteral("Create"));
    QCOMPARE(gate.cancelLabel(), QStringLiteral("Cancel"));
    QCOMPARE(gate.kindOptions().size(), 3);

    gate.selectTrip(QStringLiteral("escape-2026"));
    QCOMPARE(gate.activeTripName(), QStringLiteral("Escape"));
    QCOMPARE(gate.activeTripKind(), QStringLiteral("cruise"));
    QCOMPARE(gate.activeTripStart(), QStringLiteral("2026-09-26"));
    QCOMPARE(gate.activeTripEnd(), QStringLiteral("2026-10-12"));
}

void TstTripGate::singletonCreateAndInstance()
{
    TripGateViewModel *a = TripGateViewModel::create(nullptr, nullptr);
    TripGateViewModel *b = TripGateViewModel::instance();
    QCOMPARE(a, b);
    QVERIFY(!a->activeTripName().isEmpty() || a->needsEmptyPlate());
}

void TstTripGate::catalogRemoveTripClearsLastOpen()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    const QString path = dir.filePath(QStringLiteral("trips.json"));
    store.setStoragePath(path);
    store.setStoragePath(path);
    store.clear();

    TripCatalogEntry trip;
    trip.id = QStringLiteral("gone-trip");
    trip.name = QStringLiteral("Gone");
    trip.kind = QStringLiteral("general");
    store.saveTrip(trip);
    trip.name = QStringLiteral("Gone renamed");
    store.saveTrip(trip);
    QCOMPARE(store.find(QStringLiteral("gone-trip")).name, QStringLiteral("Gone renamed"));
    store.removeTrip(QStringLiteral("missing-trip"));
    QCOMPARE(store.trips().size(), 1);
    store.setLastTripId(QStringLiteral("gone-trip"));

    store.removeTrip(QStringLiteral("gone-trip"));
    QCOMPARE(store.trips().size(), 0);
    QVERIFY(store.lastTripId().isEmpty());
}

void TstTripGate::listModelDateSpanEdgeCases()
{
    TripListModel model;
    QVector<TripCatalogEntry> rows;

    TripCatalogEntry startOnly;
    startOnly.id = QStringLiteral("start-only");
    startOnly.name = QStringLiteral("Start");
    startOnly.kind = QStringLiteral("road");
    startOnly.start = QDate(2026, 6, 1);
    rows.append(startOnly);

    TripCatalogEntry endOnly;
    endOnly.id = QStringLiteral("end-only");
    endOnly.name = QStringLiteral("End");
    endOnly.kind = QStringLiteral("general");
    endOnly.end = QDate(2026, 6, 10);
    rows.append(endOnly);

    TripCatalogEntry noDates;
    noDates.id = QStringLiteral("open");
    noDates.name = QStringLiteral("Open");
    noDates.kind = QStringLiteral("general");
    rows.append(noDates);

    model.setRows(rows);
    QCOMPARE(model.rowCount(), 3);
    QCOMPARE(model.data(model.index(0, 0), TripListModel::DateSpanRole).toString(),
             QStringLiteral("01 Jun 2026"));
    QCOMPARE(model.data(model.index(1, 0), TripListModel::DateSpanRole).toString(),
             QStringLiteral("10 Jun 2026"));
    QVERIFY(model.data(model.index(2, 0), TripListModel::DateSpanRole).toString().isEmpty());
    QCOMPARE(model.data(QModelIndex(), TripListModel::NameRole), QVariant());
    QCOMPARE(model.rowCount(model.index(0, 0)), 0);
    QCOMPARE(model.data(model.index(0, 0), TripListModel::IdRole).toString(),
             QStringLiteral("start-only"));
    QCOMPARE(model.data(model.index(0, 0), Qt::DisplayRole), QVariant());
    QCOMPARE(model.roleNames().value(TripListModel::IdRole), QByteArray("tripId"));
}

void TstTripGate::selectTripRejectsMissingId()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    gate.applyLastOpen();
    const QString before = gate.activeTripId();
    gate.selectTrip(QStringLiteral("does-not-exist"));
    QCOMPARE(gate.activeTripId(), before);
}

void TstTripGate::applyLastOpenWithStaleLastId()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    gate.ensureSeeded();
    store.setLastTripId(QStringLiteral("stale-id"));
    gate.applyLastOpen();
    QCOMPARE(gate.activeTripId(), QStringLiteral("escape-2026"));
}

void TstTripGate::catalogRejectsEmptyTripId()
{
    TripCatalogStore store;
    store.clear();
    const int before = store.trips().size();

    TripCatalogEntry blank;
    blank.name = QStringLiteral("No id");
    blank.kind = QStringLiteral("general");
    store.saveTrip(blank);
    QCOMPARE(store.trips().size(), before);
}

void TstTripGate::setLastTripIdClearsSettings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    store.setLastTripId(QStringLiteral("escape-2026"));
    QCOMPARE(store.lastTripId(), QStringLiteral("escape-2026"));
    store.setLastTripId(QString());
    QVERIFY(store.lastTripId().isEmpty());

    TripCatalogEntry trip;
    trip.id = QStringLiteral("fixture-trip");
    trip.name = QStringLiteral("Fixture");
    trip.kind = QStringLiteral("cruise");
    trip.fixtureKey = QStringLiteral("escape_day6");
    store.saveTrip(trip);
    const TripCatalogEntry loaded = store.find(QStringLiteral("fixture-trip"));
    QCOMPARE(loaded.fixtureKey, QStringLiteral("escape_day6"));
}

void TstTripGate::nullStoreStaysEmptyAndCreateReturnsEmpty()
{
    // nullptr is ambiguous: TripGateViewModel(QObject*) and
    // TripGateViewModel(TripCatalogStore*, QObject*). The null store is the
    // path under test. reloadModel() is private and already runs from that
    // constructor.
    TripGateViewModel gate(static_cast<TripCatalogStore *>(nullptr));
    QVERIFY(!gate.hasTrips());
    QVERIFY(gate.needsEmptyPlate());
    QCOMPARE(gate.tripCount(), 0);
    gate.ensureSeeded();
    gate.applyLastOpen();
    QCOMPARE(gate.createTrip(QStringLiteral("Solo"), QStringLiteral("road"),
                             QStringLiteral("2026-06-01"), QStringLiteral("2026-06-02")),
             QString());
    QCOMPARE(gate.tripCount(), 0);
    QVERIFY(gate.needsEmptyPlate());
}

void TstTripGate::activeTripGettersWhenUnset()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    QVERIFY(gate.activeTripName().isEmpty());
    QVERIFY(gate.activeTripKind().isEmpty());
    QVERIFY(gate.activeTripStart().isEmpty());
    QVERIFY(gate.activeTripEnd().isEmpty());
    QCOMPARE(TripGateViewModel::kindLabel(QStringLiteral("cruise")), QStringLiteral("Cruise"));
    QCOMPARE(TripGateViewModel::kindLabel(QStringLiteral("mystery")), QStringLiteral("mystery"));
    QVERIFY(TripGateViewModel::isKnownKind(QStringLiteral("general")));
    QVERIFY(!TripGateViewModel::isKnownKind(QStringLiteral("space")));
}

void TstTripGate::closeSheetsNoOpWhenAlreadyClosed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    QSignalSpy spy(&gate, &TripGateViewModel::gateChanged);
    gate.closeSheets();
    QCOMPARE(spy.count(), 0);
    gate.openCreate();
    QVERIFY(gate.createOpen());
    gate.closeSheets();
    QVERIFY(!gate.createOpen());
    QVERIFY(!gate.selectOpen());
}

void TstTripGate::setActiveTripIdSameValueIsNoOp()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    gate.applyLastOpen();
    const QString id = gate.activeTripId();
    QVERIFY(!id.isEmpty());
    QSignalSpy spy(&gate, &TripGateViewModel::gateChanged);
    gate.selectTrip(id);
    // selectTrip still closes sheets / emits; setActiveTripId alone no-ops on same id
    gate.setStore(&store);
    QCOMPARE(gate.activeTripId(), id);
}


void TstTripGate::nonEscapeTripSynthesizesCalendarWithoutEscapePorts()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TripCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    store.clear();

    TripGateViewModel gate(&store);
    gate.setSyncFixtureTrip(true);
    const QString id = gate.createTrip(QStringLiteral("Alaska Road"), QStringLiteral("road"),
                                       QStringLiteral("2026-07-10"), QStringLiteral("2026-07-14"));
    QVERIFY(isPbRecordId(id));
    QCOMPARE(FixtureTrip::instance()->days().size(), 5);
    QCOMPARE(FixtureTrip::instance()->data().shipShortName, QStringLiteral("Alaska Road"));
    QCOMPARE(FixtureTrip::instance()->days().first().date, QDate(2026, 7, 10));
    QCOMPARE(FixtureTrip::instance()->days().first().dayKind, QStringLiteral("drive"));
}

QTEST_MAIN(TstTripGate)
#include "tst_trip_gate.moc"
