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

QTEST_MAIN(TstTripGate)
#include "tst_trip_gate.moc"
