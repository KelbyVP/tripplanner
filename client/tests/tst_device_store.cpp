// TDD 01 Phase 3 step 3.5: the device's durable state on the shared kvp_store.
//
// Step 5.1 landed `store` and imported the capture ledger. This is the
// declaration every other durable thing on the device now goes through, and
// the two properties that make it safe to put last-good behind it: an empty
// root holds nothing at all, and nothing lives in memory, so a second store
// over one root reads what the first one wrote.

#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <kvp/store/schema.h>

#include "store/CaptureSchema.h"
#include "store/DeviceSchema.h"
#include "store/DeviceStore.h"

using namespace kvp::store;

namespace {

QJsonObject calendarRow()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip_escape"));

    QJsonObject day;
    day.insert(QStringLiteral("date"), QStringLiteral("2026-09-28"));
    QJsonArray days;
    days.append(day);

    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("last-good"));
    row.insert(QStringLiteral("trip"), trip);
    row.insert(QStringLiteral("live_date"), QStringLiteral("2026-09-28"));
    row.insert(QStringLiteral("days"), days);
    return row;
}

} // namespace

class TstDeviceStore : public QObject
{
    Q_OBJECT

private slots:
    void everyDeclaredSchemaIsUsable();
    void theCaptureCollectionsStayCaptureSchemas();
    void anUndeclaredCollectionHasNoSchema();
    void anEmptyRootHoldsNothingAndNamesNoFile();
    void aRecordSurvivesTheStoreThatWroteIt();
    void anUndeclaredFieldIsRefusedAndWritesNothing();
    void aCalendarWithoutItsDaysIsRefused();
    void oneFilePerCollection();
    void setRootMovesTheStoreAndLeavesTheOldFileAlone();
};

void TstDeviceStore::everyDeclaredSchemaIsUsable()
{
    DeviceSchema::Provider provider;
    const QStringList names = provider.collections();
    QVERIFY(names.contains(DeviceSchema::tripCalendar()));
    QVERIFY(names.contains(DeviceSchema::leaveByAnswers()));
    QVERIFY(names.contains(CaptureSchema::media()));
    QVERIFY(names.contains(CaptureSchema::clocks()));
    // No name twice: two schemas under one name is a store that answers
    // differently depending on which one it reached first.
    QCOMPARE(QSet<QString>(names.begin(), names.end()).size(), names.size());

    for (const QString &name : names) {
        const std::optional<CollectionSchema> schema = provider.schemaFor(name);
        QVERIFY2(schema.has_value(), qPrintable(name));
        const QStringList wrong = validateSchema(*schema);
        QVERIFY2(wrong.isEmpty(), qPrintable(name + QStringLiteral(": ")
                                             + wrong.join(QStringLiteral("; "))));
        QCOMPARE(schema->name, name);
    }
}

void TstDeviceStore::theCaptureCollectionsStayCaptureSchemas()
{
    // Delegation, not a copy: a second spelling of the ledger's field list
    // would refuse rows the ledger really writes the day one of them changes.
    DeviceSchema::Provider provider;
    CaptureSchema::Provider capture;
    for (const QString &name : capture.collections()) {
        const std::optional<CollectionSchema> mine = provider.schemaFor(name);
        const std::optional<CollectionSchema> theirs = capture.schemaFor(name);
        QVERIFY(mine.has_value());
        QVERIFY(theirs.has_value());
        QCOMPARE(mine->keyField, theirs->keyField);
        QCOMPARE(mine->fields.size(), theirs->fields.size());
        for (int i = 0; i < mine->fields.size(); ++i) {
            QCOMPARE(mine->fields.at(i).name, theirs->fields.at(i).name);
            QCOMPARE(int(mine->fields.at(i).kind), int(theirs->fields.at(i).kind));
            QCOMPARE(mine->fields.at(i).required, theirs->fields.at(i).required);
        }
    }
}

void TstDeviceStore::anUndeclaredCollectionHasNoSchema()
{
    DeviceSchema::Provider provider;
    QVERIFY(!provider.schemaFor(QStringLiteral("occasions")).has_value());
    QVERIFY(!provider.schemaFor(QString()).has_value());
}

void TstDeviceStore::anEmptyRootHoldsNothingAndNamesNoFile()
{
    DeviceStore store{QString()};
    QVERIFY(store.root().isEmpty());
    QVERIFY(store.pathFor(DeviceSchema::tripCalendar()).isEmpty());
    QVERIFY(!store.records().upsert(DeviceSchema::tripCalendar(), calendarRow()).ok());
    QVERIFY(!store.records().get(DeviceSchema::tripCalendar(),
                                 QStringLiteral("last-good")).ok());
    QVERIFY(!store.records().list(DeviceSchema::tripCalendar()).ok());
    QVERIFY(!store.records().remove(DeviceSchema::tripCalendar(),
                                    QStringLiteral("last-good")).ok());
}

void TstDeviceStore::aRecordSurvivesTheStoreThatWroteIt()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    {
        DeviceStore store(tmp.path());
        QVERIFY(store.records().upsert(DeviceSchema::tripCalendar(), calendarRow()).ok());
    }
    DeviceStore reopened(tmp.path());
    const kvp::Result<QJsonObject> back =
        reopened.records().get(DeviceSchema::tripCalendar(), QStringLiteral("last-good"));
    QVERIFY(back.ok());
    QCOMPARE(back.value().value(QStringLiteral("live_date")).toString(),
             QStringLiteral("2026-09-28"));
    QCOMPARE(QDir::cleanPath(reopened.root()),
             QDir::cleanPath(QFileInfo(tmp.path()).absoluteFilePath()));
}

void TstDeviceStore::anUndeclaredFieldIsRefusedAndWritesNothing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DeviceStore store(tmp.path());
    QJsonObject row = calendarRow();
    row.insert(QStringLiteral("dayNumber"), 3);
    QVERIFY(!store.records().upsert(DeviceSchema::tripCalendar(), row).ok());
    QVERIFY(!QFileInfo::exists(store.pathFor(DeviceSchema::tripCalendar())));
}

void TstDeviceStore::aCalendarWithoutItsDaysIsRefused()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DeviceStore store(tmp.path());
    QJsonObject row = calendarRow();
    row.remove(QStringLiteral("days"));
    QVERIFY(!store.records().upsert(DeviceSchema::tripCalendar(), row).ok());

    // The one optional field really is optional.
    QJsonObject noLiveDate = calendarRow();
    noLiveDate.remove(QStringLiteral("live_date"));
    QVERIFY(store.records().upsert(DeviceSchema::tripCalendar(), noLiveDate).ok());
}

void TstDeviceStore::oneFilePerCollection()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DeviceStore store(tmp.path());
    QCOMPARE(QFileInfo(store.pathFor(DeviceSchema::leaveByAnswers())).fileName(),
             QStringLiteral("leave_by_answers.json"));
    QCOMPARE(QDir::cleanPath(QFileInfo(store.pathFor(DeviceSchema::tripCalendar()))
                                 .absolutePath()),
             QDir::cleanPath(QFileInfo(tmp.path()).absoluteFilePath()));
}

void TstDeviceStore::setRootMovesTheStoreAndLeavesTheOldFileAlone()
{
    // LeaveByViewModel holds its cache by value and re-roots it from one
    // setter (TDD 6.4.7). Re-rooting must move where the store looks, and it
    // must not touch what the previous directory already holds.
    QTemporaryDir first;
    QTemporaryDir second;
    QVERIFY(first.isValid());
    QVERIFY(second.isValid());

    DeviceStore store(first.path());
    QVERIFY(store.records().upsert(DeviceSchema::tripCalendar(), calendarRow()).ok());

    store.setRoot(second.path());
    QCOMPARE(QDir::cleanPath(store.root()),
             QDir::cleanPath(QFileInfo(second.path()).absoluteFilePath()));
    QVERIFY(!store.records().get(DeviceSchema::tripCalendar(),
                                 QStringLiteral("last-good")).ok());
    QVERIFY(QFileInfo::exists(
        QDir(first.path()).filePath(QStringLiteral("trip_calendar.json"))));

    // And an empty root afterwards holds nothing, rather than keeping the last
    // directory it was pointed at.
    store.setRoot(QString());
    QVERIFY(store.pathFor(DeviceSchema::tripCalendar()).isEmpty());
    QVERIFY(!store.records().list(DeviceSchema::tripCalendar()).ok());
}

QTEST_MAIN(TstDeviceStore)
#include "tst_device_store.moc"
