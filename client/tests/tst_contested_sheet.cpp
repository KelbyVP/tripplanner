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
    void theInstalledModelIsTheOneLastInstalled();
    void hasContestFollowsTheLoadedRow();
    void loadAnnouncesTheNewContest();
    void aVariantProposalIsTheSameProposal();
    void aQueuedProposalAnnouncesItsCollection();
    void takePullLoadsTheFirstOpenConflictWithItsRow();
    void takePullBuildsContestedFieldsFromTheConflictRowsWhenTheRowHasNone();
    void takePullSkipsResolvedAndMalformedConflicts();
    void takePullWithNoOpenConflictClearsTheSheet();
    void takePullKeepsTheRowRevWhenTheValuesCarryOne();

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

void TstContestedSheet::theInstalledModelIsTheOneLastInstalled()
{
    ContestedSheetModel *const before = ContestedSheetModel::installed();
    ContestedSheetModel first;
    ContestedSheetModel second;
    ContestedSheetModel::install(&first);
    QCOMPARE(ContestedSheetModel::installed(), &first);
    ContestedSheetModel::install(&second);
    QCOMPARE(ContestedSheetModel::installed(), &second);
    ContestedSheetModel::install(nullptr);
    QVERIFY(ContestedSheetModel::installed() == nullptr);
    ContestedSheetModel::install(before);
}

void TstContestedSheet::hasContestFollowsTheLoadedRow()
{
    ContestedSheetModel sheet;
    QVERIFY(!sheet.hasContest());
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    QVERIFY(sheet.hasContest());
    QJsonObject settled = contestedRow();
    settled.insert(QStringLiteral("contested_fields"), QJsonArray());
    sheet.load(m_synced, settled, QJsonArray());
    QVERIFY(!sheet.hasContest());
}

void TstContestedSheet::loadAnnouncesTheNewContest()
{
    ContestedSheetModel sheet;
    QSignalSpy fields(&sheet, &ContestedSheetModel::contestedFieldsChanged);
    QSignalSpy has(&sheet, &ContestedSheetModel::hasContestChanged);
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    QCOMPARE(fields.count(), 1);
    QCOMPARE(has.count(), 1);
}

void TstContestedSheet::aVariantProposalIsTheSameProposal()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    ContestedSheetModel sheet(queue);
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    QVERIFY(sheet.propose(QStringLiteral("note"), QVariant(QStringLiteral("from-qml"))));
    const QVector<QJsonObject> outbound = queue.outbound(m_synced);
    QCOMPARE(outbound.size(), 1);
    const QJsonObject note = outbound.at(0)
                                 .value(QStringLiteral("changed")).toObject()
                                 .value(QStringLiteral("note")).toObject();
    QCOMPARE(note.value(QStringLiteral("value")).toString(), QStringLiteral("from-qml"));
}

void TstContestedSheet::aQueuedProposalAnnouncesItsCollection()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    ContestedSheetModel sheet(queue);
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    QSignalSpy queued(&sheet, &ContestedSheetModel::proposalQueued);
    QSignalSpy refusal(&sheet, &ContestedSheetModel::lastRefusalChanged);
    QVERIFY(sheet.propose(QStringLiteral("note"), QJsonValue(QStringLiteral("x"))));
    QCOMPARE(queued.count(), 1);
    QCOMPARE(queued.at(0).at(0).toString(), m_synced);
    QVERIFY(refusal.count() >= 1);
}

namespace {

/// A pull line as the sync client hands it over: one collection, wire rows.
QJsonObject pullLine(const QString &collection, const QJsonArray &rows)
{
    QJsonObject line;
    line.insert(QStringLiteral("collection"), collection);
    line.insert(QStringLiteral("rows"), rows);
    return line;
}

QJsonObject wireRow(const QString &uuid, int rev, const QJsonObject &values)
{
    QJsonObject wire;
    wire.insert(QStringLiteral("uuid"), uuid);
    wire.insert(QStringLiteral("rev"), rev);
    wire.insert(QStringLiteral("values"), values);
    return wire;
}

} // namespace

void TstContestedSheet::takePullLoadsTheFirstOpenConflictWithItsRow()
{
    QJsonObject values;
    values.insert(QStringLiteral("note"), QStringLiteral("server-value"));
    values.insert(QStringLiteral("contested_fields"),
                  QJsonArray{QJsonValue(QStringLiteral("note"))});
    const QJsonObject conflict = openConflict(m_synced);
    const QJsonArray pull{
        pullLine(m_synced, QJsonArray{wireRow(QStringLiteral("row-1"), 7, values)}),
        pullLine(QStringLiteral("conflicts"),
                 QJsonArray{wireRow(QStringLiteral("c-1"), 1, conflict)})};

    ContestedSheetModel sheet;
    sheet.takePull(pull);
    QVERIFY(sheet.hasContest());
    QCOMPARE(sheet.contestedFields(), QStringList{QStringLiteral("note")});
    QCOMPARE(sheet.versions(QStringLiteral("note")).size(), 2);
}

void TstContestedSheet::takePullBuildsContestedFieldsFromTheConflictRowsWhenTheRowHasNone()
{
    // The synced row carries no contested_fields; the open conflicts name them.
    // Two conflicts on the same field, one on another field and one on another
    // entity: each field is listed once, and the other entity is left out.
    QJsonObject values;
    values.insert(QStringLiteral("note"), QStringLiteral("server-value"));
    QJsonObject sameFieldAgain = openConflict(m_synced);
    QJsonObject title = openConflict(m_synced);
    title.insert(QStringLiteral("field"), QStringLiteral("title"));
    QJsonObject noField = openConflict(m_synced);
    noField.insert(QStringLiteral("field"), QString());
    QJsonObject elsewhere = openConflict(m_synced);
    elsewhere.insert(QStringLiteral("entity_ref"), m_synced + QStringLiteral("/row-9"));
    elsewhere.insert(QStringLiteral("field"), QStringLiteral("other"));

    QJsonArray conflictRows;
    int n = 0;
    for (const QJsonObject &c : {openConflict(m_synced), sameFieldAgain, title, noField,
                                 elsewhere})
        conflictRows.append(wireRow(QStringLiteral("c-%1").arg(++n), 1, c));
    const QJsonArray pull{
        pullLine(m_synced, QJsonArray{wireRow(QStringLiteral("row-1"), 3, values)}),
        pullLine(QStringLiteral("conflicts"), conflictRows)};

    ContestedSheetModel sheet;
    sheet.takePull(pull);
    QCOMPARE(sheet.contestedFields(),
             (QStringList{QStringLiteral("note"), QStringLiteral("title")}));
}

void TstContestedSheet::takePullSkipsResolvedAndMalformedConflicts()
{
    QJsonObject resolved = openConflict(m_synced);
    resolved.insert(QStringLiteral("resolution"), QStringLiteral("  settled  "));
    QJsonObject noSlash = openConflict(m_synced);
    noSlash.insert(QStringLiteral("entity_ref"), QStringLiteral("noslash"));
    QJsonObject leadingSlash = openConflict(m_synced);
    leadingSlash.insert(QStringLiteral("entity_ref"), QStringLiteral("/row-1"));
    // The surviving conflict has no synced row in the pull, so the sheet is
    // built from the entity ref alone.
    const QJsonArray pull{pullLine(
        QStringLiteral("conflicts"),
        QJsonArray{wireRow(QStringLiteral("c-1"), 1, resolved),
                   wireRow(QStringLiteral("c-2"), 1, noSlash),
                   wireRow(QStringLiteral("c-3"), 1, leadingSlash),
                   wireRow(QStringLiteral("c-4"), 1, openConflict(m_synced))})};

    ContestedSheetModel sheet;
    sheet.takePull(pull);
    QCOMPARE(sheet.contestedFields(), QStringList{QStringLiteral("note")});
    QCOMPARE(sheet.versions(QStringLiteral("note")).size(), 2);
}

void TstContestedSheet::takePullWithNoOpenConflictClearsTheSheet()
{
    ContestedSheetModel sheet;
    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    QVERIFY(sheet.hasContest());

    QJsonObject resolved = openConflict(m_synced);
    resolved.insert(QStringLiteral("resolution"), QStringLiteral("settled"));
    sheet.takePull(QJsonArray{pullLine(QStringLiteral("conflicts"),
                                       QJsonArray{wireRow(QStringLiteral("c-1"), 1, resolved)})});
    QVERIFY(!sheet.hasContest());
    QVERIFY(sheet.contestedFields().isEmpty());

    sheet.load(m_synced, contestedRow(), QJsonArray{openConflict(m_synced)});
    sheet.takePull(QJsonArray());
    QVERIFY(!sheet.hasContest());
}

void TstContestedSheet::takePullKeepsTheRowRevWhenTheValuesCarryOne()
{
    // A proposal's base_rev comes from the loaded row: the wire rev when the
    // values have none, the values' own rev when they do.
    QJsonObject withRev;
    withRev.insert(QStringLiteral("note"), QStringLiteral("server-value"));
    withRev.insert(QStringLiteral("rev"), 11);
    QJsonObject without;
    without.insert(QStringLiteral("note"), QStringLiteral("server-value"));

    int device = 0;
    for (const auto &[values, expected] : {std::pair<QJsonObject, int>{withRev, 11},
                                           std::pair<QJsonObject, int>{without, 9}}) {
        // A fresh queue each time: a second proposal on the same field would
        // coalesce into the first and say nothing about the rev.
        DeviceStore store(QDir(m_dir.path()).filePath(QStringLiteral("q%1").arg(++device)));
        WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
        ContestedSheetModel sheet(queue);
        sheet.takePull(QJsonArray{
            pullLine(m_synced, QJsonArray{wireRow(QStringLiteral("row-1"), 9, values)}),
            pullLine(QStringLiteral("conflicts"),
                     QJsonArray{wireRow(QStringLiteral("c-1"), 1, openConflict(m_synced))})});
        QVERIFY2(sheet.propose(QStringLiteral("note"), QJsonValue(QStringLiteral("pick"))),
                 qPrintable(sheet.lastRefusal()));
        const QVector<QJsonObject> outbound = queue.outbound(m_synced);
        QCOMPARE(outbound.size(), 1);
        QCOMPARE(outbound.at(0).value(QStringLiteral("base_rev")).toInt(), expected);
    }
}

QTEST_MAIN(TstContestedSheet)
#include "tst_contested_sheet.moc"
