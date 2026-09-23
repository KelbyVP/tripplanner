#include <QObject>
#include <QTest>
#include <QTemporaryDir>
#include "TasteProfile.h"
#include "TasteProfileService.h"

class tst_taste_profile : public QObject
{
    Q_OBJECT

private slots:
    void testDefaultProfile();
    void testRoundtripPersistence();
    void testPrivacyIsolationK5();
    void testHardConflictProjectionK41();
    void testEmptyStorageDirAndBlankTraveler();
};

void tst_taste_profile::testDefaultProfile()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    TasteProfileService svc(tempDir.path());

    TasteProfile p = svc.loadProfile(QStringLiteral("traveler_1"));
    QCOMPARE(p.travelerId, QStringLiteral("traveler_1"));
    QCOMPARE(p.mobility, QStringLiteral("moderate"));
    QCOMPARE(p.maxWalkMin, 20);
    QCOMPARE(p.splitOk, true);
    QVERIFY(p.interestTags.isEmpty());
    QVERIFY(p.hardFood.isEmpty());
}

void tst_taste_profile::testRoundtripPersistence()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    TasteProfileService svc(tempDir.path());

    TasteProfile p;
    p.travelerId = QStringLiteral("traveler_alice");
    p.mobility = QStringLiteral("low");
    p.maxWalkMin = 15;
    p.splitOk = false;
    p.interestTags = QStringList{QStringLiteral("art"), QStringLiteral("quiet")};
    p.hardFood = QStringList{QStringLiteral("shellfish")};
    p.softFood = QStringList{QStringLiteral("spicy")};
    p.hardActivity = QStringList{QStringLiteral("heights"), QStringLiteral("strenuous")};
    p.softActivity = QStringList{QStringLiteral("crowds")};
    p.pairWith = QStringLiteral("traveler_bob");
    p.notes = QStringLiteral("Wheelchair accessible entrances required");

    QVERIFY(svc.saveProfile(p));

    TasteProfile loaded = svc.loadProfile(QStringLiteral("traveler_alice"));
    QCOMPARE(loaded.travelerId, QStringLiteral("traveler_alice"));
    QCOMPARE(loaded.mobility, QStringLiteral("low"));
    QCOMPARE(loaded.maxWalkMin, 15);
    QCOMPARE(loaded.splitOk, false);
    QCOMPARE(loaded.interestTags, (QStringList{QStringLiteral("art"), QStringLiteral("quiet")}));
    QCOMPARE(loaded.hardFood, (QStringList{QStringLiteral("shellfish")}));
    QCOMPARE(loaded.hardActivity, (QStringList{QStringLiteral("heights"), QStringLiteral("strenuous")}));
    QCOMPARE(loaded.pairWith, QStringLiteral("traveler_bob"));
    QCOMPARE(loaded.notes, QStringLiteral("Wheelchair accessible entrances required"));
}

void tst_taste_profile::testPrivacyIsolationK5()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    TasteProfileService svc(tempDir.path());

    TasteProfile p;
    p.travelerId = QStringLiteral("traveler_secret");
    p.mobility = QStringLiteral("low");
    p.maxWalkMin = 10;
    p.splitOk = true;
    p.interestTags = QStringList{QStringLiteral("museums"), QStringLiteral("bistros")};
    p.hardFood = QStringList{QStringLiteral("peanuts")};
    p.hardActivity = QStringList{QStringLiteral("stairs")};
    p.notes = QStringLiteral("Severe allergy");

    QVERIFY(svc.saveProfile(p));

    // K5: exportTripInterests MUST contain interest_tags and split_ok ONLY.
    QJsonObject tripExport = svc.exportTripInterests(QStringLiteral("traveler_secret"));
    QVERIFY(tripExport.contains(QStringLiteral("interest_tags")));
    QVERIFY(tripExport.contains(QStringLiteral("split_ok")));
    QCOMPARE(tripExport.value(QStringLiteral("split_ok")).toBool(), true);

    // Assert strictly that T4 personal fields are NOT exposed on trip scope
    QVERIFY(!tripExport.contains(QStringLiteral("mobility")));
    QVERIFY(!tripExport.contains(QStringLiteral("max_walk_min")));
    QVERIFY(!tripExport.contains(QStringLiteral("hard_food")));
    QVERIFY(!tripExport.contains(QStringLiteral("soft_food")));
    QVERIFY(!tripExport.contains(QStringLiteral("hard_activity")));
    QVERIFY(!tripExport.contains(QStringLiteral("soft_activity")));
    QVERIFY(!tripExport.contains(QStringLiteral("notes")));
    QVERIFY(!tripExport.contains(QStringLiteral("pair_with")));
}

void tst_taste_profile::testHardConflictProjectionK41()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    TasteProfileService svc(tempDir.path());

    TasteProfile p;
    p.travelerId = QStringLiteral("traveler_bob");
    p.hardFood = QStringList{QStringLiteral("seafood"), QStringLiteral("shellfish")};
    p.softFood = QStringList{QStringLiteral("pork")};
    p.hardActivity = QStringList{QStringLiteral("heights")};
    p.softActivity = QStringList{QStringLiteral("kayak")};
    svc.saveProfile(p);

    // Hard conflict on food
    QVERIFY(svc.hasHardConflict(QStringLiteral("traveler_bob"), QStringList{QStringLiteral("lunch"), QStringLiteral("seafood")}));

    // Hard conflict on activity
    QVERIFY(svc.hasHardConflict(QStringLiteral("traveler_bob"), QStringList{QStringLiteral("rooftop"), QStringLiteral("heights")}));

    // Soft conflict does NOT trigger hard conflict (K41)
    QVERIFY(!svc.hasHardConflict(QStringLiteral("traveler_bob"), QStringList{QStringLiteral("lunch"), QStringLiteral("pork")}));
    QVERIFY(!svc.hasHardConflict(QStringLiteral("traveler_bob"), QStringList{QStringLiteral("tour"), QStringLiteral("kayak")}));

    // Unrelated activity does not conflict
    QVERIFY(!svc.hasHardConflict(QStringLiteral("traveler_bob"), QStringList{QStringLiteral("walk"), QStringLiteral("park")}));
}

void tst_taste_profile::testEmptyStorageDirAndBlankTraveler()
{
    const QString emptyDir;
    TasteProfileService svc(emptyDir);
    const QString stored = svc.storagePathFor(QStringLiteral("a"));
    QVERIFY(stored.contains(QStringLiteral("taste_profiles")));
    TasteProfile blank;
    QVERIFY(!svc.saveProfile(blank));
}

QTEST_MAIN(tst_taste_profile)
#include "tst_taste_profile.moc"
