// TP-13. Trip catalog + gate: last-open, create, select, empty plate.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "TripCatalogStore.h"
#include "TripGateViewModel.h"

class TstTripGate : public QObject
{
    Q_OBJECT

private slots:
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
};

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
    gate.closeSheets();
    QVERIFY(!gate.createOpen());

    QCOMPARE(gate.brandLine(), QStringLiteral("TripPlanner"));
    QCOMPARE(gate.kindOptions().size(), 3);

    gate.selectTrip(QStringLiteral("escape-2026"));
    QCOMPARE(gate.activeTripName(), QStringLiteral("Escape"));
    QCOMPARE(gate.activeTripKind(), QStringLiteral("cruise"));
    QCOMPARE(gate.activeTripStart(), QStringLiteral("2026-09-26"));
    QCOMPARE(gate.activeTripEnd(), QStringLiteral("2026-10-12"));
}

QTEST_MAIN(TstTripGate)
#include "tst_trip_gate.moc"
