// B2: legacy catalog migration must survive the switch from the anonymous
// "default" scope to the signed-in user scope.
#include <QtTest>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>

#include "DayEventStore.h"
#include "SegmentCatalogStore.h"
#include "TripCatalogStore.h"

namespace {

bool writeJson(const QString &path, const QJsonObject &body)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(body).toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

QJsonObject tripRow(const QString &id, const QString &name)
{
    QJsonObject row;
    row.insert(QStringLiteral("id"), id);
    row.insert(QStringLiteral("name"), name);
    row.insert(QStringLiteral("kind"), QStringLiteral("general"));
    return row;
}

} // namespace

class TstScopedCatalogMigration : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void legacyRowsFollowTheActiveUserScope();
    void failedLegacyReadIsRetried();

private:
    QTemporaryDir m_settingsDir;
};

void TstScopedCatalogMigration::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("ScopedCatalogMigration"));
}

void TstScopedCatalogMigration::legacyRowsFollowTheActiveUserScope()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString tripJson = dir.filePath(QStringLiteral("trips.json"));
    QJsonObject tripDoc;
    tripDoc.insert(QStringLiteral("trips"),
                   QJsonArray{tripRow(QStringLiteral("legacy-trip"),
                                      QStringLiteral("Legacy Trip"))});
    QVERIFY(writeJson(tripJson, tripDoc));

    const QString segmentJson = dir.filePath(QStringLiteral("segments.json"));
    QJsonObject segmentRow;
    segmentRow.insert(QStringLiteral("id"), QStringLiteral("legacy-seg"));
    segmentRow.insert(QStringLiteral("tripId"), QStringLiteral("legacy-trip"));
    segmentRow.insert(QStringLiteral("kind"), QStringLiteral("flight"));
    QJsonObject segmentDoc;
    segmentDoc.insert(QStringLiteral("segments"), QJsonArray{segmentRow});
    QVERIFY(writeJson(segmentJson, segmentDoc));

    const QString eventJson = dir.filePath(QStringLiteral("events.json"));
    QJsonObject eventRow;
    eventRow.insert(QStringLiteral("id"), QStringLiteral("legacy-evt"));
    eventRow.insert(QStringLiteral("tripId"), QStringLiteral("legacy-trip"));
    eventRow.insert(QStringLiteral("date"), QStringLiteral("2026-12-21"));
    eventRow.insert(QStringLiteral("start"), QStringLiteral("09:30"));
    eventRow.insert(QStringLiteral("name"), QStringLiteral("Citadel Walk"));
    eventRow.insert(QStringLiteral("scope"), QStringLiteral("Trip"));
    QJsonObject eventDoc;
    eventDoc.insert(QStringLiteral("events"), QJsonArray{eventRow});
    QVERIFY(writeJson(eventJson, eventDoc));

    // Each store loads its legacy JSON during construction/setStoragePath while
    // the scope is still the anonymous "default" scope.
    TripCatalogStore trips;
    trips.setStoragePath(tripJson);
    QCOMPARE(trips.trips().size(), 1);
    trips.setLastTripId(QStringLiteral("legacy-trip"));

    SegmentCatalogStore segments;
    segments.setStoragePath(segmentJson);
    QCOMPARE(segments.forTrip(QStringLiteral("legacy-trip")).size(), 1);

    DayEventStore events;
    events.setStoragePath(eventJson);
    QCOMPARE(events.forDate(QDate(2026, 12, 21)).size(), 1);

    // ServerSession supplies the signed-in user id after the stores are built.
    trips.setScopeId(QStringLiteral("user-42"));
    segments.setScopeId(QStringLiteral("user-42"));
    events.setScopeId(QStringLiteral("user-42"));

    QCOMPARE(trips.trips().size(), 1);
    QCOMPARE(trips.find(QStringLiteral("legacy-trip")).name,
             QStringLiteral("Legacy Trip"));
    QCOMPARE(trips.lastTripId(), QStringLiteral("legacy-trip"));
    QCOMPARE(segments.forTrip(QStringLiteral("legacy-trip")).size(), 1);
    QCOMPARE(events.forDate(QDate(2026, 12, 21)).size(), 1);

    // The move is persisted, not just a view: a fresh store at the user scope
    // reads the same rows.
    TripCatalogStore reloaded;
    reloaded.setStoragePath(tripJson);
    reloaded.setScopeId(QStringLiteral("user-42"));
    QCOMPARE(reloaded.trips().size(), 1);
    QCOMPARE(reloaded.lastTripId(), QStringLiteral("legacy-trip"));
}

void TstScopedCatalogMigration::failedLegacyReadIsRetried()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString tripJson = dir.filePath(QStringLiteral("trips.json"));
    {
        QFile broken(tripJson);
        QVERIFY(broken.open(QIODevice::WriteOnly | QIODevice::Truncate));
        broken.write("{ this is not json");
    }

    TripCatalogStore trips;
    trips.setStoragePath(tripJson);
    QVERIFY(trips.trips().isEmpty());

    // Repair the legacy file. A failed read must not count as a completed
    // migration, so the next load has to import the rows.
    QJsonObject doc;
    doc.insert(QStringLiteral("trips"),
               QJsonArray{tripRow(QStringLiteral("recovered-trip"),
                                  QStringLiteral("Recovered Trip"))});
    QVERIFY(writeJson(tripJson, doc));

    trips.setScopeId(QStringLiteral("user-7"));
    QCOMPARE(trips.trips().size(), 1);
    QCOMPARE(trips.find(QStringLiteral("recovered-trip")).name,
             QStringLiteral("Recovered Trip"));
}

QTEST_MAIN(TstScopedCatalogMigration)
#include "tst_scoped_catalog_migration.moc"
