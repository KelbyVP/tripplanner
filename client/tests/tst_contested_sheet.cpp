// TDD 01 Phase 5 step 5.3, the client half of the contested-fields rule.
//
// The server built the resolution path (defect D-3) and pins it with its own
// tests. This file covers the surface the spec leaves unbuilt: reading a
// synced row's `contested_fields`, showing the contesting versions side by
// side, and turning a tap into a PROPOSAL through the ordinary sync push -
// never writing `conflicts.resolution`, `participants`, or subtracting
// `contested_fields` directly.
//
// The wire row and conflict rows are built here by hand because the server's
// shape is already held to the migrations by host/tests/schema. The queue is a
// real `WriteQueue` over a `DeviceStore`, so a proposal is verified to land on
// the queue this device would push - the ordinary path, not a special one.

#include "TpNoModalDialogs.h"
#include "TpSyncPack.h"

#include <QtTest>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QTemporaryDir>

#include <kvp/store/recordstore.h>
#include <kvp/sync/registry.h>

#include "store/DeviceSchema.h"
#include "store/DeviceStore.h"
#include "sync/SyncedCollections.h"
#include "sync/WriteProject.h"
#include "sync/WriteQueue.h"

#include "conflict/ContestedSheetModel.h"

using kvp::sync::CollectionRegistry;

namespace {

/// A synced wire row the server marked as contesting `note`.
QJsonObject contestedRow()
{
    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("row-1"));
    row.insert(QStringLiteral("rev"), 4);
    row.insert(QStringLiteral("note"), QStringLiteral("server-value"));
    row.insert(QStringLiteral("contested_fields"),
               QJsonArray{QJsonValue(QStringLiteral("note"))});
    return row;
}

/// One open conflict row contesting `note` on `<collection>/row-1`, with two
/// versions. The collection is handed in rather than named, so this suite does
/// not pin the pack to a particular collection.
QJsonObject openConflict(const QString &collection)
{
    QJsonArray list;
    QJsonObject a;
    a.insert(QStringLiteral("field"), QStringLiteral("note"));
    a.insert(QStringLiteral("by"), QStringLiteral("u-amy"));
    a.insert(QStringLiteral("at"), QStringLiteral("2026-09-28 09:00:00.000Z"));
    a.insert(QStringLiteral("value"), QStringLiteral("server-value"));
    list.append(a);
    QJsonObject b;
    b.insert(QStringLiteral("field"), QStringLiteral("note"));
    b.insert(QStringLiteral("by"), QStringLiteral("u-ben"));
    b.insert(QStringLiteral("at"), QStringLiteral("2026-09-28 10:30:00.000Z"));
    b.insert(QStringLiteral("value"), QStringLiteral("their-value"));
    list.append(b);

    QJsonObject conflict;
    conflict.insert(QStringLiteral("entity_ref"), collection + QStringLiteral("/row-1"));
    conflict.insert(QStringLiteral("field"), QStringLiteral("note"));
    conflict.insert(QStringLiteral("versions"), list);
    conflict.insert(QStringLiteral("resolution"), QString());
    return conflict;
}

} // namespace

class TstContestedSheet : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void loadReadsTheContestedFieldsOffTheRow();
    void versionsComeFromTheOpenConflictForThisEntity();
    void aResolvedConflictRowIsNotShown();
    void anotherEntitysConflictIsNotShown();
    void aTapIsAProposalThroughTheOrdinaryPush();
    void proposingAnUncontestedFieldIsRefused();
    void noQueueRefusesEveryProposal();
    void setWriteQueueIsTheSamePathAsTheConstructor();
    void versionsSkipAMismatchedFieldANonArrayAndAForeignVersion();
    void aRefusedEnqueueNamesTheQueueRefusal();

private:
    QJsonObject m_pack;
    QString m_synced;
    CollectionRegistry m_registry;
    QTemporaryDir m_dir;
};

void TstContestedSheet::init()
{
    m_pack = TpSyncPack::shippedSyncPack();
    QVERIFY(!m_pack.isEmpty());
    m_synced = TpSyncPack::firstSyncedCollection(m_pack);
    QVERIFY(!m_synced.isEmpty());
    m_registry = SyncedCollections::fromPack(m_pack);
    QVERIFY(m_registry.syncs(m_synced));
    QDir(m_dir.path()).removeRecursively();
    QVERIFY(QDir().mkpath(m_dir.path()));
}

void TstContestedSheet::loadReadsTheContestedFieldsOffTheRow()
{
    ContestedSheetModel sheet;
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    QCOMPARE(sheet.contestedFields(), QStringList{QStringLiteral("note")});
}

void TstContestedSheet::versionsComeFromTheOpenConflictForThisEntity()
{
    ContestedSheetModel sheet;
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    const QVariantList versions = sheet.versions(QStringLiteral("note"));
    QCOMPARE(versions.size(), 2);
    const QVariantMap first = versions.at(0).toMap();
    QCOMPARE(first.value(QStringLiteral("by")).toString(), QStringLiteral("u-amy"));
    QCOMPARE(first.value(QStringLiteral("at")).toString(),
             QStringLiteral("2026-09-28 09:00:00.000Z"));
    QCOMPARE(first.value(QStringLiteral("value")).toString(), QStringLiteral("server-value"));
    const QVariantMap second = versions.at(1).toMap();
    QCOMPARE(second.value(QStringLiteral("by")).toString(), QStringLiteral("u-ben"));
    QCOMPARE(second.value(QStringLiteral("value")).toString(), QStringLiteral("their-value"));
}

void TstContestedSheet::aResolvedConflictRowIsNotShown()
{
    QJsonObject resolved = openConflict(m_synced);
    resolved.insert(QStringLiteral("resolution"), QStringLiteral("settled by u-amy at rev 5"));
    ContestedSheetModel sheet;
    sheet.load(m_synced, contestedRow(), QJsonArray{resolved});
    QVERIFY(sheet.versions(QStringLiteral("note")).isEmpty());
}

void TstContestedSheet::anotherEntitysConflictIsNotShown()
{
    QJsonObject other = openConflict(m_synced);
    other.insert(QStringLiteral("entity_ref"), QStringLiteral("days/row-9"));
    ContestedSheetModel sheet;
    sheet.load(m_synced, contestedRow(), QJsonArray{other});
    QVERIFY(sheet.versions(QStringLiteral("note")).isEmpty());
}

// A tap is a PROPOSAL, not a resolution: the chosen value rides the ordinary
// sync push, and the model never writes `conflicts.resolution` or subtracts
// `contested_fields` itself. Here the proposal is verified to land on the queue
// as an envelope this device would push, and nothing else is queued anywhere.
void TstContestedSheet::aTapIsAProposalThroughTheOrdinaryPush()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    ContestedSheetModel sheet(queue);
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});

    QVERIFY(sheet.propose(QStringLiteral("note"), QJsonValue(QStringLiteral("amy-picks"))));
    QVERIFY(sheet.lastRefusal().isEmpty());

    // The proposal is the ordinary envelope this device would push.
    const QVector<QJsonObject> outbound = queue.outbound(m_synced);
    QCOMPARE(outbound.size(), 1);
    const QJsonObject envelope = outbound.at(0);
    QCOMPARE(envelope.value(QStringLiteral("uuid")).toString(), QStringLiteral("row-1"));
    QCOMPARE(envelope.value(QStringLiteral("base_rev")).toInt(), 4);
    const QJsonObject changed = envelope.value(QStringLiteral("changed")).toObject();
    const QJsonObject note = changed.value(QStringLiteral("note")).toObject();
    QCOMPARE(note.value(QStringLiteral("value")).toString(), QStringLiteral("amy-picks"));
    QCOMPARE(note.value(QStringLiteral("base")).toString(), QStringLiteral("server-value"));
}

void TstContestedSheet::proposingAnUncontestedFieldIsRefused()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    ContestedSheetModel sheet(queue);
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});

    QVERIFY(!sheet.propose(QStringLiteral("other"), QJsonValue(QStringLiteral("x"))));
    QVERIFY(sheet.lastRefusal().contains(QStringLiteral("contested")));
    QVERIFY(queue.outbound(m_synced).isEmpty());
}

void TstContestedSheet::noQueueRefusesEveryProposal()
{
    ContestedSheetModel sheet;
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    QVERIFY(!sheet.propose(QStringLiteral("note"), QJsonValue(QStringLiteral("x"))));
    QVERIFY(!sheet.lastRefusal().isEmpty());
}

void TstContestedSheet::setWriteQueueIsTheSamePathAsTheConstructor()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    ContestedSheetModel sheet;
    sheet.setWriteQueue(&queue);
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    QVERIFY(sheet.propose(QStringLiteral("note"), QJsonValue(QStringLiteral("via-setter"))));
    QCOMPARE(queue.outbound(m_synced).size(), 1);
}

void TstContestedSheet::versionsSkipAMismatchedFieldANonArrayAndAForeignVersion()
{
    QJsonObject wrongField = openConflict(m_synced);
    wrongField.insert(QStringLiteral("field"), QStringLiteral("title"));
    QJsonObject noList = openConflict(m_synced);
    noList.insert(QStringLiteral("versions"), QStringLiteral("not-a-list"));
    QJsonObject foreign = openConflict(m_synced);
    QJsonArray versions = foreign.value(QStringLiteral("versions")).toArray();
    QJsonObject other;
    other.insert(QStringLiteral("field"), QStringLiteral("title"));
    other.insert(QStringLiteral("by"), QStringLiteral("u-cy"));
    versions.append(other);
    foreign.insert(QStringLiteral("versions"), versions);

    ContestedSheetModel sheet;
    sheet.load(m_synced, contestedRow(), QJsonArray{wrongField, noList, foreign});
    const QVariantList shown = sheet.versions(QStringLiteral("note"));
    QCOMPARE(shown.size(), 2);
    QCOMPARE(shown.at(0).toMap().value(QStringLiteral("by")).toString(),
             QStringLiteral("u-amy"));
}

void TstContestedSheet::aRefusedEnqueueNamesTheQueueRefusal()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QString());
    ContestedSheetModel sheet(queue);
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    QVERIFY(!sheet.propose(QStringLiteral("note"), QJsonValue(QStringLiteral("x"))));
    QVERIFY(sheet.lastRefusal().contains(QStringLiteral("device id")));
}

QTEST_MAIN(TstContestedSheet)
#include "tst_contested_sheet.moc"
