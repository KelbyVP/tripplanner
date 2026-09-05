// TDD 01 Phase 5 step 5.1's exit condition: `index.json` -> store import green.
//
// Brief 15's `index.json` is a hand-rolled ledger, sanctioned as an interim
// store while capture shipped ahead of this library. This is the seam that
// retires it: the same rows, checked against a declared schema, in the shared
// kvp_store.
//
// The ledger is not a fixture here. Every case writes it through the real
// FileCaptureIndex, so the schema is checked against what the app actually
// writes rather than against a copy of it that can drift - which is exactly how
// the fabricated caption fixtures hid a missing column for weeks.

#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <kvp/core/atomicfile.h>
#include <kvp/store/recordstore.h>

#include "capture/CaptureIndex.h"
#include "fake/FakePlatformServices.h"
#include "store/CaptureIndexImport.h"
#include "store/CaptureSchema.h"

using namespace kvp::store;

namespace {

const QString kPhotoId = QStringLiteral("c0ffee00-0000-4000-8000-000000000001");
const QString kClockId = QStringLiteral("c0ffee00-0000-4000-8000-000000000002");
const QString kAnchorId = QStringLiteral("c0ffee00-0000-4000-8000-000000000003");

CaptureRecord samplePhoto()
{
    CaptureRecord row;
    row.id = kPhotoId;
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.path = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".jpg");
    row.mime = QStringLiteral("image/jpeg");
    row.bytes = 12;
    row.sha256 = QStringLiteral("abc123");
    row.wallAt = QStringLiteral("2026-09-27T14:05:00Z");
    row.shipAt = QStringLiteral("2026-09-27T10:05:00");
    row.dayDate = QStringLiteral("2026-09-27");
    row.clockConfidence = 0.9;
    row.fixAccuracyM = 12.5;
    row.scopeKind = QStringLiteral("personal");
    row.reviewState = QStringLiteral("kept");
    row.backup = QStringLiteral("local_only");
    row.screenState = QStringLiteral("unscreened");
    return row;
}

ClockObservation sampleObservation()
{
    ClockObservation obs;
    obs.id = kClockId;
    obs.entryId = kPhotoId;
    obs.dayDate = QStringLiteral("2026-09-27");
    obs.detectedOffsetMin = -240;
    obs.confidence = 0.8;
    obs.source = QStringLiteral("device");
    obs.observedAt = QStringLiteral("2026-09-27T14:05:00Z");
    return obs;
}

ClockObservation sampleAnchor()
{
    ClockObservation obs;
    obs.id = kAnchorId;
    obs.rowKind = QStringLiteral("anchor");
    obs.bootId = QStringLiteral("boot-1");
    obs.monoMs = 1000;
    obs.wallMs = 2000;
    obs.trustedMs = 3000;
    obs.trustedSource = QStringLiteral("ntp");
    obs.uncertaintyMs = 40;
    obs.tzOffsetMin = -240;
    obs.shipOffsetMin = -240;
    return obs;
}

} // namespace

class TstCaptureIndexImport : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void everyDeclaredSchemaIsWellFormed();
    void theProviderDeclaresTheTwoLedgerCollectionsAndNothingElse();

    void aLedgerWrittenByTheRealIndexImportsGreen();
    void everyMediaKeyTheLedgerWroteReachesTheStore();
    void anAnchorRowAndAnObservationRowBothImport();
    void importingTwiceLeavesOneRowPerId();

    void aMissingIndexIsRefused();
    void anIndexThatDoesNotParseIsRefused();
    void anEntriesKeyThatIsNotAnArrayIsRefused();
    void aClocksKeyThatIsNotAnArrayIsRefused();
    void anEntryThatIsNotAnObjectIsRefused();
    void anUndeclaredKeyFailsTheImportAndNamesTheField();
    void aRowWithNoIdIsRefused();
    void nothingIsWrittenWhenARowIsRefused();
    void nothingIsWrittenWhenTheSecondCollectionCannotBeWritten();

    void aTombstoneRowIsRefusedRatherThanSilentlyDropped();
    void aConflictRowIsRefusedRatherThanSilentlyDropped();

    void aNullCoordsRowImportsBecauseTheLedgerWritesNullForNoFix();
    void anEmptyStoreRootIsRefused();

private:
    QString ledgerPath() const { return m_ledger.filePath(QStringLiteral("index.json")); }
    void writeLedger(const CaptureRecord &row, const ClockObservation *clock = nullptr);
    QJsonObject readLedger() const;
    void putLedger(const QJsonObject &body) const;
    kvp::Result<CaptureImportSummary> runImport(IRecordStore &store) const;

    QTemporaryDir m_ledger;
    QTemporaryDir m_store;
    FakePlatformServices m_platform;
    CaptureSchema::Provider m_schemas;
};

void TstCaptureIndexImport::init()
{
    QDir(m_ledger.path()).removeRecursively();
    QDir(m_store.path()).removeRecursively();
    QVERIFY(QDir().mkpath(m_ledger.path()));
    QVERIFY(QDir().mkpath(m_store.path()));
}

void TstCaptureIndexImport::writeLedger(const CaptureRecord &row, const ClockObservation *clock)
{
    FileCaptureIndex index(m_ledger.path(), m_platform);
    QVERIFY(index.append(row));
    if (clock)
        QVERIFY(index.appendClock(*clock));
}

QJsonObject TstCaptureIndexImport::readLedger() const
{
    QFile file(ledgerPath());
    if (!file.open(QIODevice::ReadOnly))
        return QJsonObject();
    return QJsonDocument::fromJson(file.readAll()).object();
}

void TstCaptureIndexImport::putLedger(const QJsonObject &body) const
{
    QFile out(ledgerPath());
    QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    out.write(QJsonDocument(body).toJson());
    out.close();
}

kvp::Result<CaptureImportSummary> TstCaptureIndexImport::runImport(IRecordStore &store) const
{
    return importCaptureIndex(ledgerPath(), store);
}

void TstCaptureIndexImport::everyDeclaredSchemaIsWellFormed()
{
    for (const QString &name : m_schemas.collections()) {
        const std::optional<CollectionSchema> schema = m_schemas.schemaFor(name);
        QVERIFY2(schema.has_value(), qPrintable(name));
        QCOMPARE(validateSchema(*schema), QStringList());
        QCOMPARE(schema->name, name);
    }
}

void TstCaptureIndexImport::theProviderDeclaresTheTwoLedgerCollectionsAndNothingElse()
{
    QStringList names = m_schemas.collections();
    names.sort();
    QCOMPARE(names, QStringList({QStringLiteral("capture_clocks"),
                                 QStringLiteral("capture_media")}));
    QVERIFY(!m_schemas.schemaFor(QStringLiteral("capture_ghosts")).has_value());
}

void TstCaptureIndexImport::aLedgerWrittenByTheRealIndexImportsGreen()
{
    const ClockObservation obs = sampleObservation();
    writeLedger(samplePhoto(), &obs);

    FileRecordStore store(m_store.path(), m_schemas);
    const auto done = runImport(store);
    QVERIFY2(done.ok(), qPrintable(done.ok() ? QString() : done.error().message));
    QCOMPARE(done.value().media, 1);
    QCOMPARE(done.value().clocks, 1);

    const auto got = store.get(CaptureSchema::media(), kPhotoId);
    QVERIFY(got.ok());
    QCOMPARE(got.value().value(QStringLiteral("kind")).toString(), QStringLiteral("photo"));
    QCOMPARE(got.value().value(QStringLiteral("bytes")).toInt(), 12);
    QCOMPARE(got.value().value(QStringLiteral("fix_accuracy_m")).toDouble(), 12.5);
}

void TstCaptureIndexImport::everyMediaKeyTheLedgerWroteReachesTheStore()
{
    writeLedger(samplePhoto());
    FileRecordStore store(m_store.path(), m_schemas);
    QVERIFY(runImport(store).ok());

    const QJsonObject wrote = readLedger().value(QStringLiteral("entries")).toArray()
                                  .at(0).toObject();
    QVERIFY(!wrote.isEmpty());
    const auto got = store.get(CaptureSchema::media(), kPhotoId);
    QVERIFY(got.ok());
    for (auto it = wrote.constBegin(); it != wrote.constEnd(); ++it) {
        QVERIFY2(got.value().contains(it.key()), qPrintable(it.key()));
        QVERIFY2(got.value().value(it.key()) == it.value(), qPrintable(it.key()));
    }
}

void TstCaptureIndexImport::anAnchorRowAndAnObservationRowBothImport()
{
    // The two clock shapes share one array and one collection: an anchor names
    // boot_id and mono_ms, an observation names entry_id and confidence, and
    // neither carries the other's keys. Only `id` can be required.
    const ClockObservation obs = sampleObservation();
    writeLedger(samplePhoto(), &obs);
    {
        FileCaptureIndex index(m_ledger.path(), m_platform);
        const ClockObservation anchor = sampleAnchor();
        QVERIFY(index.appendClock(anchor));
    }

    FileRecordStore store(m_store.path(), m_schemas);
    const auto done = runImport(store);
    QVERIFY2(done.ok(), qPrintable(done.ok() ? QString() : done.error().message));
    QCOMPARE(done.value().clocks, 2);
    QVERIFY(store.get(CaptureSchema::clocks(), kClockId).ok());
    const auto anchor = store.get(CaptureSchema::clocks(), kAnchorId);
    QVERIFY(anchor.ok());
    QCOMPARE(anchor.value().value(QStringLiteral("boot_id")).toString(),
             QStringLiteral("boot-1"));
}

void TstCaptureIndexImport::importingTwiceLeavesOneRowPerId()
{
    const ClockObservation obs = sampleObservation();
    writeLedger(samplePhoto(), &obs);
    FileRecordStore store(m_store.path(), m_schemas);
    QVERIFY(runImport(store).ok());
    QVERIFY(runImport(store).ok());
    const auto media = store.list(CaptureSchema::media());
    QVERIFY(media.ok());
    QCOMPARE(media.value().size(), 1);
    const auto clocks = store.list(CaptureSchema::clocks());
    QVERIFY(clocks.ok());
    QCOMPARE(clocks.value().size(), 1);
}

void TstCaptureIndexImport::aMissingIndexIsRefused()
{
    FileRecordStore store(m_store.path(), m_schemas);
    const auto refused = runImport(store);
    QVERIFY(!refused.ok());
    QCOMPARE(refused.error().code, kvp::ErrorCode::FileMissing);
}

void TstCaptureIndexImport::anIndexThatDoesNotParseIsRefused()
{
    QFile out(ledgerPath());
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write("{ not json");
    out.close();
    FileRecordStore store(m_store.path(), m_schemas);
    const auto refused = runImport(store);
    QVERIFY(!refused.ok());
    QCOMPARE(refused.error().code, kvp::ErrorCode::Parse);
}

void TstCaptureIndexImport::anEntriesKeyThatIsNotAnArrayIsRefused()
{
    writeLedger(samplePhoto());
    QJsonObject body = readLedger();
    body.insert(QStringLiteral("entries"), QJsonObject());
    putLedger(body);
    FileRecordStore store(m_store.path(), m_schemas);
    QVERIFY(!runImport(store).ok());
}

void TstCaptureIndexImport::aClocksKeyThatIsNotAnArrayIsRefused()
{
    writeLedger(samplePhoto());
    QJsonObject body = readLedger();
    body.insert(QStringLiteral("clocks"), 7);
    putLedger(body);
    FileRecordStore store(m_store.path(), m_schemas);
    QVERIFY(!runImport(store).ok());
}

void TstCaptureIndexImport::anEntryThatIsNotAnObjectIsRefused()
{
    writeLedger(samplePhoto());
    QJsonObject body = readLedger();
    body.insert(QStringLiteral("entries"), QJsonArray{3});
    putLedger(body);
    FileRecordStore store(m_store.path(), m_schemas);
    QVERIFY(!runImport(store).ok());
}

void TstCaptureIndexImport::anUndeclaredKeyFailsTheImportAndNamesTheField()
{
    // A key nothing declares is the whole reason for an injected schema. If it
    // imported quietly, an import bug and a schema change would look the same.
    writeLedger(samplePhoto());
    QJsonObject body = readLedger();
    QJsonArray entries = body.value(QStringLiteral("entries")).toArray();
    QJsonObject row = entries.at(0).toObject();
    row.insert(QStringLiteral("nickname"), QStringLiteral("K"));
    entries.replace(0, row);
    body.insert(QStringLiteral("entries"), entries);
    putLedger(body);

    FileRecordStore store(m_store.path(), m_schemas);
    const auto refused = runImport(store);
    QVERIFY(!refused.ok());
    QVERIFY(refused.error().message.contains(QStringLiteral("nickname")));
}

void TstCaptureIndexImport::aRowWithNoIdIsRefused()
{
    writeLedger(samplePhoto());
    QJsonObject body = readLedger();
    QJsonArray entries = body.value(QStringLiteral("entries")).toArray();
    QJsonObject row = entries.at(0).toObject();
    row.insert(QStringLiteral("id"), QString());
    entries.replace(0, row);
    body.insert(QStringLiteral("entries"), entries);
    putLedger(body);

    FileRecordStore store(m_store.path(), m_schemas);
    QVERIFY(!runImport(store).ok());
}

void TstCaptureIndexImport::nothingIsWrittenWhenARowIsRefused()
{
    writeLedger(samplePhoto());
    QJsonObject body = readLedger();
    QJsonArray entries = body.value(QStringLiteral("entries")).toArray();
    QJsonObject bad = entries.at(0).toObject();
    bad.insert(QStringLiteral("id"), QStringLiteral("second"));
    bad.insert(QStringLiteral("nickname"), QStringLiteral("K"));
    entries.append(bad);
    body.insert(QStringLiteral("entries"), entries);
    putLedger(body);

    FileRecordStore store(m_store.path(), m_schemas);
    QVERIFY(!runImport(store).ok());
    // The good row ahead of it must not be left behind as a half import.
    const auto media = store.list(CaptureSchema::media());
    QVERIFY(media.ok());
    QVERIFY(media.value().isEmpty());
}

void TstCaptureIndexImport::nothingIsWrittenWhenTheSecondCollectionCannotBeWritten()
{
    // The other half of all or nothing, and the half a validated-then-looped
    // import never had. Every row here is legal, so the refusal comes from the
    // WRITE: the clock rows cannot land, and the media rows that would have
    // gone in ahead of them must not be left behind either. A half import is
    // the worst of the three outcomes, because it looks like a success to the
    // next caller, and it looks that way whether validation or the disk was
    // what stopped it.
    const ClockObservation obs = sampleObservation();
    writeLedger(samplePhoto(), &obs);

    FileRecordStore store(m_store.path(), m_schemas);
    QVERIFY(QDir().mkpath(
        kvp::AtomicScratchPath(store.pathFor(CaptureSchema::clocks()))));

    const auto refused = runImport(store);
    QVERIFY(!refused.ok());
    const auto media = store.list(CaptureSchema::media());
    QVERIFY(media.ok());
    QVERIFY(media.value().isEmpty());
    QVERIFY(!QFile::exists(store.pathFor(CaptureSchema::media())));
}

void TstCaptureIndexImport::aTombstoneRowIsRefusedRatherThanSilentlyDropped()
{
    // Tombstones belong to step 5.3. Nothing writes one today, so this refusal
    // fires the day 5.3 lands and someone forgets to extend the import - which
    // is the point. Dropping rows quietly is how a ledger loses a delete.
    writeLedger(samplePhoto());
    QJsonObject body = readLedger();
    body.insert(QStringLiteral("tombstones"),
                QJsonArray{QJsonObject{{QStringLiteral("id"), QStringLiteral("t1")}}});
    putLedger(body);
    FileRecordStore store(m_store.path(), m_schemas);
    const auto refused = runImport(store);
    QVERIFY(!refused.ok());
    QVERIFY(refused.error().message.contains(QStringLiteral("tombstone")));
}

void TstCaptureIndexImport::aConflictRowIsRefusedRatherThanSilentlyDropped()
{
    writeLedger(samplePhoto());
    QJsonObject body = readLedger();
    body.insert(QStringLiteral("conflicts"),
                QJsonArray{QJsonObject{{QStringLiteral("id"), QStringLiteral("k1")}}});
    putLedger(body);
    FileRecordStore store(m_store.path(), m_schemas);
    const auto refused = runImport(store);
    QVERIFY(!refused.ok());
    QVERIFY(refused.error().message.contains(QStringLiteral("conflict")));
}

void TstCaptureIndexImport::aNullCoordsRowImportsBecauseTheLedgerWritesNullForNoFix()
{
    writeLedger(samplePhoto());
    const QJsonObject wrote = readLedger().value(QStringLiteral("entries")).toArray()
                                  .at(0).toObject();
    QVERIFY(wrote.value(QStringLiteral("coords")).isNull());
    FileRecordStore store(m_store.path(), m_schemas);
    QVERIFY(runImport(store).ok());
}

void TstCaptureIndexImport::anEmptyStoreRootIsRefused()
{
    writeLedger(samplePhoto());
    FileRecordStore store(QString(), m_schemas);
    QVERIFY(!runImport(store).ok());
}

QTEST_MAIN(TstCaptureIndexImport)
#include "tst_capture_index_import.moc"
