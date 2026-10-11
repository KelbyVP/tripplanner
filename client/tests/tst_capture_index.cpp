// Brief 15 PR 1. FileCaptureIndex ledger, mutators, unmatched-file recovery,
// K3 version/identity/lossless, K21 no device_local.json.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSet>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>
#include <QBuffer>
#include <QDateTime>
#include <QImage>
#include <QTimeZone>
#include <QUuid>

#include "JsonFileStore.h"
#include "capture/CaptureHash.h"
#include "capture/CaptureIndex.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakePlatformServices.h"

namespace {

const QString kPhotoId = QStringLiteral("c0ffee00-0000-4000-8000-000000000001");
const QString kDevice = QStringLiteral("8f3c0a1e-4b2d-4c1a-9e0f-7a6b5c4d3e2f");

QStringList observationKeys()
{
    return {
        QStringLiteral("id"),
        QStringLiteral("entry_id"),
        QStringLiteral("device_local_id"),
        QStringLiteral("segment_id"),
        QStringLiteral("day_date"),
        QStringLiteral("detected_offset_min"),
        QStringLiteral("confidence"),
        QStringLiteral("source"),
        QStringLiteral("observed_at"),
    };
}

QStringList entryKeys()
{
    return {
        QStringLiteral("id"),
        QStringLiteral("kind"),
        QStringLiteral("source"),
        QStringLiteral("import_filename"),
        QStringLiteral("import_captured_at"),
        QStringLiteral("import_device"),
        QStringLiteral("path"),
        QStringLiteral("poster"),
        QStringLiteral("duration_ms"),
        QStringLiteral("sha256"),
        QStringLiteral("bytes"),
        QStringLiteral("mime"),
        QStringLiteral("wall_at"),
        QStringLiteral("ship_at"),
        QStringLiteral("port_at"),
        QStringLiteral("day_date"),
        QStringLiteral("day_id"),
        QStringLiteral("occasion_id"),
        QStringLiteral("coords"),
        QStringLiteral("fix_accuracy_m"),
        QStringLiteral("place_name"),
        QStringLiteral("pixels_upright"),
        QStringLiteral("hold_baked"),
        QStringLiteral("hold_degrees"),
        QStringLiteral("ship_offset_min"),
        QStringLiteral("clock_confidence"),
        QStringLiteral("offset_source"),
        QStringLiteral("device_local_id"),
        QStringLiteral("scope_kind"),
        QStringLiteral("scope_id"),
        QStringLiteral("caption"),
        QStringLiteral("transcript"),
        QStringLiteral("screened"),
        QStringLiteral("screen_state"),
        QStringLiteral("import_route"),
        QStringLiteral("review_state"),
        QStringLiteral("trash_after"),
        QStringLiteral("backup"),
        QStringLiteral("remote_id"),
    };
}

CaptureRecord samplePhoto()
{
    CaptureRecord row;
    row.id = kPhotoId;
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.path = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".jpg");
    row.mime = QStringLiteral("image/jpeg");
    row.bytes = 12;
    row.sha256 = QStringLiteral("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    row.wallAt = QStringLiteral("2026-09-27T14:03:11-03:00");
    row.shipAt = QStringLiteral("2026-09-27T17:03:11+00:00");
    row.dayDate = QStringLiteral("2026-09-27");
    row.dayId = QStringLiteral("day_01");
    row.coords = CaptureCoords{44.65, -63.57};
    row.fixAccuracyM = 12.0;
    row.placeName = QStringLiteral("Halifax");
    row.shipOffsetMin = 0;
    row.clockConfidence = 0.4;
    row.offsetSource = QStringLiteral("day_field");
    row.scopeKind = QStringLiteral("personal");
    row.reviewState = QStringLiteral("kept");
    row.backup = QStringLiteral("local_only");
    return row;
}

CaptureRecord withRemote(CaptureRecord row,
                         const QString &remote = QStringLiteral("remote-1"))
{
    row.remoteId = remote;
    return row;
}

ClockObservation sampleClock()
{
    ClockObservation obs;
    obs.id = QStringLiteral("d1000000-0000-4000-8000-000000000001");
    obs.entryId = kPhotoId;
    obs.dayDate = QStringLiteral("2026-09-27");
    obs.detectedOffsetMin = -180;
    obs.confidence = 0.4;
    obs.source = QStringLiteral("day_field");
    obs.observedAt = QStringLiteral("2026-09-27T14:03:11-03:00");
    return obs;
}

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool ok = file.write(bytes) == bytes.size();
    file.close();
    return ok;
}

QByteArray readRaw(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QJsonObject readJson(const QString &path)
{
    return QJsonDocument::fromJson(readRaw(path)).object();
}

QString indexPath(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("index.json"));
}

QByteArray jpegOf(const QImage &image)
{
    QByteArray jpeg;
    QBuffer buf(&jpeg);
    if (!buf.open(QIODevice::WriteOnly))
        return {};
    if (!image.save(&buf, "JPEG", 92))
        return {};
    buf.close();
    return jpeg;
}

// The still encoder inserts this APP1. QImageWriter does not, so a file that
// still carries it was never rewritten by the wide-only repair.
QByteArray withCaptureExif(QByteArray jpeg)
{
    if (jpeg.size() < 2)
        return {};
    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    QByteArray app1;
    app1.append(char(0xFF));
    app1.append(char(0xE1));
    const int len = payload.size() + 2;
    app1.append(char((len >> 8) & 0xFF));
    app1.append(char(len & 0xFF));
    app1.append(payload);
    QByteArray out;
    out.append(jpeg.left(2));
    out.append(app1);
    out.append(jpeg.mid(2));
    return out;
}

bool patchFirstEntry(const QString &root, const QJsonObject &fields)
{
    const QString path = indexPath(root);
    QFile indexFile(path);
    if (!indexFile.open(QIODevice::ReadOnly))
        return false;
    QJsonObject body = QJsonDocument::fromJson(indexFile.readAll()).object();
    indexFile.close();
    QJsonArray entries = body.value(QStringLiteral("entries")).toArray();
    if (entries.isEmpty())
        return false;
    QJsonObject entry = entries.at(0).toObject();
    for (auto it = fields.begin(); it != fields.end(); ++it)
        entry.insert(it.key(), it.value());
    entries.replace(0, entry);
    body.insert(QStringLiteral("entries"), entries);
    if (!indexFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    indexFile.write(QJsonDocument(body).toJson(QJsonDocument::Compact));
    return true;
}

QImage tallProbe()
{
    QImage tall(2, 4, QImage::Format_RGB32);
    tall.fill(Qt::red);
    tall.setPixel(1, 3, qRgb(0, 0, 255));
    return tall;
}

QStringList sourcesUnder(const QString &relative)
{
    const QString root =
        QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative);
    QStringList hits;
    QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        if (file.readAll().contains("device_local.json"))
            hits.append(path);
    }
    return hits;
}

} // namespace

class TstCaptureIndex : public QObject
{
    Q_OBJECT

private slots:
    void emptyRootDoesNoIoOnConstruction();
    void missingRootDoesNoIoOnConstruction();
    void appendRoundTripsEverySchemaKey();
    void versionIsFirstKeyAndIsOne();
    void idIsUuidAndStable();
    void clocksCountSurvivesRoundTrip();
    void loadKeepsObservationAndAnchorRows();
    void appendClockRowKindRoundTrips();
    void higherVersionRefusesLoad();
    void corruptIndexLeavesStateAndMedia();
    void nonArrayEntriesAreCorrupt();
    void tmpIsRecoveredWhenIndexIsMissing();
    void setCaptionTrimsAndAcceptsFiveHundred();
    void setCaptionRefusesFiveHundredOne();
    void setCaptionEmptyIsLegal();
    void widePhotoIsTurnedOnce();
    void importedPhotoIsMarkedUprightWithoutADecode();
    void anEmptyRootRefusesTheRepairAndTheBackupWrite();
    void aMissingPhotoFileIsLeftUnmarked();
    void aNoteIsNotGivenTheGpsPlace();
    void newTakePersistsCaptureHoldDegrees();
    void uprightPortraitIsNotTurned();
    void tallUnmarkedPortraitStaysTall();
    void uprightPortraitBeforeHoldBakeStaysTall();
    void rewrittenTallCaptureIsLeftAlone();
    void portraitCommittedAfterHoldBakeStaysTall();
    void emptyPlaceTakesTheGpsFix();
    void getMissReturnsEmptyId();
    void confirmTrashAndRestore();
    void confirmTrashMissingIdIsFalse();
    void purgeExpiredDeletesOnlyExpiredTrash();
    void ingestWritesBytesAndSetsPath();
    void ingestDoesNotTruncateLiveFileWhenScratchIsBlocked();
    void ingestFailureLeavesNoDestination();
    void ingestEmptyBytesDoesNotWrite();
    void ingestMatchesRemoteIdThenId();
    void ingestSkipsTrash();
    void ingestKeepsLocalCaption();
    void ingestDropsScreeningKeysAndServerId();
    void recoversUnmatchedJpg();
    void recoversVoiceAndVideoAndPairsPoster();
    void nonUuidStemKeepsFilename();
    void unknownExtensionIsNotRecovered();
    void noDeviceLocalJsonAfterWrites();
    void sourceTreeDoesNotNameDeviceLocalJson();
    void stubDeviceIdIsStableAndNotFromAFile();
    void fakeAppendListsVisible();
    void appendOnAFileRootFails();
    void coordsNullRoundTrips();
    void appendAssignsIdWhenEmpty();
    void recoversUnmatchedBesideExistingIndex();
    void ingestUsesWallDateWhenDayDateEmpty();
    void ingestVoiceAndVideoExtensions();
    void blockedMutatorsRefuse();
    void clocksNonArrayIsCorrupt();
    void recoverVideoWithoutPoster();
    void confirmTrashUsesUtcNowByDefault();
    void ingestUsesNowWhenDayAndWallEmpty();
    void skipNonObjectEntries();
    void recoveryDoesNotDuplicateIndexedPath();
    void ingestEmptyRemoteIdIsZero();
    void ingestUnknownRemoteIdIsZero();
    void ingestEmptyIdWithRemoteKeepsLocalId();
    void ingestTombstonedRemoteIdIsZero();
    void ingestCaptionConflictKeepsLocal();
    void ingestWrongCreatedByIsZero();
    void purgeExpiredWritesTombstone();
    void missingTombstonesKeyIsNotCorrupt();
    void ingestFailsWhenDateFolderIsAFile();
    void skipNonObjectClocks();
    void purgeSkipsUnparseableTrashAfter();
    void listVisibleReturnsImportedAndAppCaptureTogether();
    void importedIndexJsonStoresNoUrlOrPickedId();
    void promotionRefusesUnscreenedAndScanDoesNotScreen();
    void aScreenedVerdictRoundTripsWithTheModelItWasTakenUnder();
    void aVerdictOnARowThatIsNotThereWritesNothing();
    void aVerdictThatContradictsItselfReadsBackHeldBackAndNotPromotable();
    void aBatchOfVerdictsIsOneWriteAndSkipsWhatIsNotThere();
    void commitFilePosterOkMediaWriteFailsRemovesPoster();
    void commitFileSaveFalseRemovesMediaAndPoster();
    void commitFileSaveFalseAfterRenameRestoresSrc();
    void commitFilePersistsClockInSameDocument();
    void commitFileHashesTempBeforeRename();
    void commitFileRefusesEmptyMediaAndFillsClockIds();
    void fakeCommitFileFailNextAppendRollsBack();
    void ingestTakesRemoteCaptionWhenLocalEmpty();
    void recoverSkipsTombstonedStem();
    void conflictsNonObjectIsSkipped();
    void baseIndexDefaultsAreEmpty();
    void setTranscriptAndEmptyReviewRoundTrip();
    void setBackupStatePersistsAndRoundTrips();
    void setBackupStateRefusesMissingAndBlocked();
    void setBackupStatesIsOneWriteAndSkipsMissing();
    void setBackupStateSaveFailureLeavesLocalOnlyInMemoryAndOnDisk();
    void setBackupStatesSaveFailureLeavesAllLocalOnly();
    void wireJsonCarriesExactlyTheAllowListAndNeverScreening();
    void wireFieldRefusesNamesOutsideTheAllowList();
};

void TstCaptureIndex::emptyRootDoesNoIoOnConstruction()
{
    FakePlatformServices platform;
    FileCaptureIndex idx(QString(), platform);
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(!idx.append(samplePhoto()));
    QVERIFY(!idx.appendClock(sampleClock()));
    QVERIFY(!idx.commitFile(samplePhoto(), QByteArrayLiteral("jpeg-bytes"), QByteArray(),
                            QString(), sampleClock()));
    QVERIFY(!QFileInfo::exists(QStringLiteral("index.json")));
    QVERIFY(!QFileInfo::exists(QStringLiteral("device_local.json")));
}

void TstCaptureIndex::missingRootDoesNoIoOnConstruction()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
    QVERIFY(!QFileInfo::exists(root));
    FakePlatformServices platform;
    FileCaptureIndex idx(root, platform);
    QVERIFY(!QFileInfo::exists(root));
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(!QFileInfo::exists(root));
}

void TstCaptureIndex::appendRoundTripsEverySchemaKey()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    row.importFilename.clear();
    row.importCapturedAt.clear();
    row.importDevice.clear();
    row.poster.clear();
    row.portAt.clear();
    row.occasionId.clear();
    row.scopeId.clear();
    row.caption.clear();
    row.transcript.clear();
    row.screened = false;
    row.screenState = QStringLiteral("unscreened");
    row.importRoute.clear();
    row.trashAfter.clear();
    row.remoteId.clear();
    QVERIFY(idx.append(row));
    QVERIFY(idx.appendClock(sampleClock()));

    const QJsonObject root = readJson(indexPath(tmp.path()));
    const QJsonArray entries = root.value(QStringLiteral("entries")).toArray();
    QCOMPARE(entries.size(), 1);
    const QJsonObject json = entries.at(0).toObject();
    const QStringList keys = json.keys();
    const QStringList expected = entryKeys();
    QCOMPARE(QSet<QString>(keys.begin(), keys.end()),
             QSet<QString>(expected.begin(), expected.end()));
    QVERIFY(json.value(QStringLiteral("coords")).isObject());
    QCOMPARE(json.value(QStringLiteral("coords")).toObject().value(QStringLiteral("lat")).toDouble(),
             44.65);
    QCOMPARE(json.value(QStringLiteral("scope_kind")).toString(), QStringLiteral("personal"));
    QCOMPARE(json.value(QStringLiteral("backup")).toString(), QStringLiteral("local_only"));
    QCOMPARE(json.value(QStringLiteral("device_local_id")).toString(), kDevice);
    QCOMPARE(root.value(QStringLiteral("device_local_id")).toString(), kDevice);
    QVERIFY(!json.contains(QStringLiteral("server_id")));

    FileCaptureIndex loaded(tmp.path(), platform);
    const CaptureRecord back = loaded.get(kPhotoId);
    QCOMPARE(back.id, row.id);
    QCOMPARE(back.kind, row.kind);
    QCOMPARE(back.source, row.source);
    QCOMPARE(back.path, row.path);
    QCOMPARE(back.mime, row.mime);
    QCOMPARE(back.wallAt, row.wallAt);
    QCOMPARE(back.shipAt, row.shipAt);
    QVERIFY(back.portAt.isEmpty());
    QCOMPARE(back.dayDate, row.dayDate);
    QVERIFY(back.coords.has_value());
    QCOMPARE(back.coords->lat, 44.65);
    QCOMPARE(back.coords->lon, -63.57);
    QCOMPARE(back.reviewState, QStringLiteral("kept"));
    QCOMPARE(loaded.listVisible().size(), 1);
    QVERIFY(loaded.listTrash().isEmpty());
}

void TstCaptureIndex::versionIsFirstKeyAndIsOne()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));

    const QByteArray raw = readRaw(indexPath(tmp.path()));
    const int versionAt = raw.indexOf("\"version\"");
    QVERIFY(versionAt >= 0);
    QVERIFY(versionAt < raw.indexOf("\"device_local_id\""));
    QVERIFY(versionAt < raw.indexOf("\"entries\""));
    QVERIFY(versionAt < raw.indexOf("\"clocks\""));
    QCOMPARE(readJson(indexPath(tmp.path())).value(QStringLiteral("version")).toInt(), 1);
    QVERIFY(!QFileInfo::exists(JsonFileStore::tempPathFor(indexPath(tmp.path()))));
}

void TstCaptureIndex::idIsUuidAndStable()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    QVERIFY(!QUuid::fromString(kPhotoId).isNull());
    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.get(kPhotoId).id, kPhotoId);
}

void TstCaptureIndex::clocksCountSurvivesRoundTrip()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    QVERIFY(idx.appendClock(sampleClock()));
    const QJsonObject obsJson = readJson(indexPath(tmp.path()))
                                    .value(QStringLiteral("clocks"))
                                    .toArray()
                                    .at(0)
                                    .toObject();
    const QStringList keys = obsJson.keys();
    const QStringList expected = observationKeys();
    QCOMPARE(QSet<QString>(keys.begin(), keys.end()),
             QSet<QString>(expected.begin(), expected.end()));
    ClockObservation second = sampleClock();
    second.id = QStringLiteral("d1000000-0000-4000-8000-000000000002");
    QVERIFY(idx.appendClock(second));
    QCOMPARE(readJson(indexPath(tmp.path())).value(QStringLiteral("clocks")).toArray().size(), 2);

    FileCaptureIndex loaded(tmp.path(), platform);
    QVERIFY(loaded.setCaption(kPhotoId, QStringLiteral("ok")));
    QCOMPARE(readJson(indexPath(tmp.path())).value(QStringLiteral("clocks")).toArray().size(), 2);
}

void TstCaptureIndex::loadKeepsObservationAndAnchorRows()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex seed(tmp.path(), platform);
    QVERIFY(seed.append(samplePhoto()));
    QVERIFY(seed.appendClock(sampleClock()));

    QJsonObject root = readJson(indexPath(tmp.path()));
    QJsonArray clocks = root.value(QStringLiteral("clocks")).toArray();
    QJsonObject anchor;
    anchor.insert(QStringLiteral("id"), QStringLiteral("a9000000-0000-4000-8000-000000000001"));
    anchor.insert(QStringLiteral("row_kind"), QStringLiteral("anchor"));
    anchor.insert(QStringLiteral("boot_id"), QStringLiteral("b7f2c1d0-0000-4000-8000-000000000001"));
    anchor.insert(QStringLiteral("mono_ms"), 51240000);
    anchor.insert(QStringLiteral("wall_ms"), 1791668400000.0);
    anchor.insert(QStringLiteral("trusted_ms"), 1791668399820.0);
    anchor.insert(QStringLiteral("trusted_source"), QStringLiteral("gnss"));
    anchor.insert(QStringLiteral("uncertainty_ms"), 250);
    anchor.insert(QStringLiteral("tz_offset_min"), -180);
    anchor.insert(QStringLiteral("ship_offset_min"), -180);
    clocks.append(anchor);
    root.insert(QStringLiteral("clocks"), clocks);
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));

    FileCaptureIndex loaded(tmp.path(), platform);
    QVERIFY(loaded.setCaption(kPhotoId, QStringLiteral("x")));
    const QJsonArray back =
        readJson(indexPath(tmp.path())).value(QStringLiteral("clocks")).toArray();
    QCOMPARE(back.size(), 2);
    const QJsonObject a = back.at(1).toObject();
    QCOMPARE(a.value(QStringLiteral("row_kind")).toString(), QStringLiteral("anchor"));
    QCOMPARE(a.value(QStringLiteral("boot_id")).toString(),
             QStringLiteral("b7f2c1d0-0000-4000-8000-000000000001"));
    QCOMPARE(a.value(QStringLiteral("mono_ms")).toDouble(), 51240000);
    QCOMPARE(a.value(QStringLiteral("wall_ms")).toDouble(), 1791668400000.0);
    QCOMPARE(a.value(QStringLiteral("trusted_ms")).toDouble(), 1791668399820.0);
    QCOMPARE(a.value(QStringLiteral("trusted_source")).toString(), QStringLiteral("gnss"));
    QCOMPARE(a.value(QStringLiteral("uncertainty_ms")).toInt(), 250);
    QCOMPARE(a.value(QStringLiteral("tz_offset_min")).toInt(), -180);
    QCOMPARE(a.value(QStringLiteral("ship_offset_min")).toInt(), -180);
}

void TstCaptureIndex::appendClockRowKindRoundTrips()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    ClockObservation obs = sampleClock();
    obs.rowKind = QStringLiteral("observation");
    QVERIFY(idx.appendClock(obs));
    const QJsonObject json = readJson(indexPath(tmp.path()))
                                 .value(QStringLiteral("clocks"))
                                 .toArray()
                                 .at(0)
                                 .toObject();
    QCOMPARE(json.value(QStringLiteral("row_kind")).toString(),
             QStringLiteral("observation"));
    FileCaptureIndex loaded(tmp.path(), platform);
    QVERIFY(loaded.setCaption(kPhotoId, QStringLiteral("x")));
    const QJsonObject back = readJson(indexPath(tmp.path()))
                                 .value(QStringLiteral("clocks"))
                                 .toArray()
                                 .at(0)
                                 .toObject();
    QCOMPARE(back.value(QStringLiteral("row_kind")).toString(),
             QStringLiteral("observation"));
}

void TstCaptureIndex::higherVersionRefusesLoad()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("device_local_id"), kDevice);
    QJsonObject entry;
    entry.insert(QStringLiteral("id"), kPhotoId);
    entry.insert(QStringLiteral("kind"), QStringLiteral("photo"));
    QJsonArray entries;
    entries.append(entry);
    root.insert(QStringLiteral("entries"), entries);
    root.insert(QStringLiteral("clocks"), QJsonArray());
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));

    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(idx.get(kPhotoId).id.isEmpty());
    QVERIFY(!idx.append(samplePhoto()));
    QCOMPARE(readJson(indexPath(tmp.path())).value(QStringLiteral("version")).toInt(), 2);
}

void TstCaptureIndex::corruptIndexLeavesStateAndMedia()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString media = QDir(tmp.path()).filePath(
        QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".jpg"));
    QVERIFY(writeRaw(media, QByteArrayLiteral("jpeg-bytes")));
    QVERIFY(writeRaw(indexPath(tmp.path()), QByteArrayLiteral("{ not json")));

    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QTest::ignoreMessage(QtWarningMsg, "index_corrupt");
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(QFile::exists(indexPath(tmp.path())));
    QVERIFY(QFile::exists(media));
    QCOMPARE(readRaw(indexPath(tmp.path())), QByteArrayLiteral("{ not json"));
    QVERIFY(!idx.append(samplePhoto()));
}

void TstCaptureIndex::nonArrayEntriesAreCorrupt()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("entries"), QStringLiteral("nope"));
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QTest::ignoreMessage(QtWarningMsg, "index_corrupt");
    QVERIFY(idx.listVisible().isEmpty());
}

void TstCaptureIndex::tmpIsRecoveredWhenIndexIsMissing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex seed(tmp.path(), platform);
    QVERIFY(seed.append(samplePhoto()));
    const QByteArray good = readRaw(indexPath(tmp.path()));
    QVERIFY(writeRaw(JsonFileStore::tempPathFor(indexPath(tmp.path())), good));
    QVERIFY(QFile::remove(indexPath(tmp.path())));

    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.get(kPhotoId).id, kPhotoId);
}

void TstCaptureIndex::setCaptionTrimsAndAcceptsFiveHundred()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    QVERIFY(idx.setCaption(kPhotoId, QStringLiteral("  hi  ")));
    QCOMPARE(idx.get(kPhotoId).caption, QStringLiteral("hi"));
    const QString cap(500, QLatin1Char('a'));
    QVERIFY(idx.setCaption(kPhotoId, cap));
    QCOMPARE(idx.get(kPhotoId).caption.size(), 500);
}

void TstCaptureIndex::setCaptionRefusesFiveHundredOne()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    QVERIFY(idx.setCaption(kPhotoId, QStringLiteral("kept")));
    QVERIFY(!idx.setCaption(kPhotoId, QString(501, QLatin1Char('b'))));
    QCOMPARE(idx.get(kPhotoId).caption, QStringLiteral("kept"));
    QVERIFY(!idx.setCaption(QStringLiteral("missing"), QStringLiteral("x")));
}

void TstCaptureIndex::setCaptionEmptyIsLegal()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    QVERIFY(idx.setCaption(kPhotoId, QStringLiteral("text")));
    QVERIFY(idx.setCaption(kPhotoId, QString()));
    QVERIFY(idx.get(kPhotoId).caption.isEmpty());
}

void TstCaptureIndex::getMissReturnsEmptyId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.get(kPhotoId).id.isEmpty());
}

void TstCaptureIndex::confirmTrashAndRestore()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    const QDateTime now(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC);
    idx.setNowForTest(now);
    QVERIFY(idx.confirmTrash(kPhotoId));
    QCOMPARE(idx.listVisible().size(), 0);
    QCOMPARE(idx.listTrash().size(), 1);
    QCOMPARE(idx.get(kPhotoId).reviewState, QStringLiteral("trash"));
    QCOMPARE(idx.get(kPhotoId).trashAfter, now.addDays(7).toString(Qt::ISODate));
    QVERIFY(!idx.restore(QStringLiteral("missing")));
    QVERIFY(idx.restore(kPhotoId));
    QCOMPARE(idx.get(kPhotoId).reviewState, QStringLiteral("kept"));
    QVERIFY(idx.get(kPhotoId).trashAfter.isEmpty());
    QVERIFY(idx.listTrash().isEmpty());
    QVERIFY(!idx.restore(kPhotoId));
}

void TstCaptureIndex::confirmTrashMissingIdIsFalse()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(!idx.confirmTrash(kPhotoId));
}

void TstCaptureIndex::purgeExpiredDeletesOnlyExpiredTrash()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord a = samplePhoto();
    CaptureRecord b = samplePhoto();
    b.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000002");
    b.path = QStringLiteral("2026-09-27/") + b.id + QStringLiteral(".jpg");
    QVERIFY(idx.append(a));
    QVERIFY(idx.append(b));
    const QString pathA = QDir(tmp.path()).filePath(a.path);
    const QString pathB = QDir(tmp.path()).filePath(b.path);
    QVERIFY(writeRaw(pathA, QByteArrayLiteral("a")));
    QVERIFY(writeRaw(pathB, QByteArrayLiteral("b")));

    const QDateTime now(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC);
    idx.setNowForTest(now);
    QVERIFY(idx.confirmTrash(a.id));
    idx.setNowForTest(now.addDays(6));
    QVERIFY(idx.confirmTrash(b.id));
    idx.setNowForTest(now.addDays(8));
    QCOMPARE(idx.purgeExpired(), 1);
    QVERIFY(!QFile::exists(pathA));
    QVERIFY(QFile::exists(pathB));
    QVERIFY(idx.get(a.id).id.isEmpty());
    QCOMPARE(idx.get(b.id).id, b.id);
    QCOMPARE(idx.purgeExpired(), 0);
}

void TstCaptureIndex::ingestWritesBytesAndSetsPath()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = withRemote(samplePhoto());
    QVERIFY(idx.append(row));
    row.path.clear();
    const QByteArray bytes = QByteArrayLiteral("jpeg-bytes");
    QVERIFY(idx.ingestRemote(row, bytes));
    const CaptureRecord back = idx.get(kPhotoId);
    QVERIFY(back.path.endsWith(kPhotoId + QStringLiteral(".jpg")));
    QVERIFY(back.path.startsWith(QStringLiteral("2026-09-27/")));
    QCOMPARE(readRaw(QDir(tmp.path()).filePath(back.path)), bytes);
    QCOMPARE(idx.mediaRoot(), tmp.path());
    QVERIFY(!idx.isProtected(kPhotoId));
}

void TstCaptureIndex::ingestDoesNotTruncateLiveFileWhenScratchIsBlocked()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = withRemote(samplePhoto());
    QVERIFY(idx.append(row));
    const QByteArray first = QByteArrayLiteral("first-bytes");
    QVERIFY(idx.ingestRemote(row, first));
    const QString abs = QDir(tmp.path()).filePath(idx.get(kPhotoId).path);
    QCOMPARE(readRaw(abs), first);
    QVERIFY(QDir().mkpath(JsonFileStore::tempPathFor(abs)));
    QVERIFY(!idx.ingestRemote(row, QByteArrayLiteral("second-bytes")));
    QCOMPARE(readRaw(abs), first);
}

void TstCaptureIndex::ingestFailureLeavesNoDestination()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = withRemote(samplePhoto());
    QVERIFY(idx.append(row));
    const QString abs = QDir(tmp.path()).filePath(row.path);
    QVERIFY(QDir().mkpath(JsonFileStore::tempPathFor(abs)));
    QVERIFY(!idx.ingestRemote(row, QByteArrayLiteral("jpeg-bytes")));
    QVERIFY(!QFile::exists(abs));
}

void TstCaptureIndex::ingestEmptyBytesDoesNotWrite()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    QVERIFY(!idx.ingestRemote(row, QByteArray()));
    QVERIFY(idx.get(kPhotoId).id.isEmpty());
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(row.path)));
}

void TstCaptureIndex::ingestMatchesRemoteIdThenId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord local = samplePhoto();
    local.remoteId = QStringLiteral("remote-1");
    QVERIFY(idx.append(local));

    CaptureRecord incoming = samplePhoto();
    incoming.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000099");
    incoming.remoteId = QStringLiteral("remote-1");
    incoming.placeName = QStringLiteral("Sydney");
    QVERIFY(idx.ingestRemote(incoming, QByteArrayLiteral("x")));
    QCOMPARE(idx.get(kPhotoId).placeName, QStringLiteral("Sydney"));
    QVERIFY(idx.get(incoming.id).id.isEmpty());

    CaptureRecord byId = samplePhoto();
    byId.remoteId.clear();
    byId.placeName = QStringLiteral("Halifax");
    QVERIFY(!idx.ingestRemote(byId, QByteArrayLiteral("y")));
    QCOMPARE(idx.get(kPhotoId).placeName, QStringLiteral("Sydney"));
}

void TstCaptureIndex::ingestSkipsTrash()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto())));
    idx.setNowForTest(QDateTime(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC));
    QVERIFY(idx.confirmTrash(kPhotoId));
    CaptureRecord incoming = withRemote(samplePhoto());
    incoming.placeName = QStringLiteral("nope");
    QVERIFY(!idx.ingestRemote(incoming, QByteArrayLiteral("z")));
    QCOMPARE(idx.get(kPhotoId).reviewState, QStringLiteral("trash"));
    QCOMPARE(idx.get(kPhotoId).placeName, QStringLiteral("Halifax"));
}

void TstCaptureIndex::ingestKeepsLocalCaption()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto())));
    QVERIFY(idx.setCaption(kPhotoId, QStringLiteral("local")));
    CaptureRecord incoming = withRemote(samplePhoto());
    incoming.caption.clear();
    QVERIFY(idx.ingestRemote(incoming, QByteArrayLiteral("x")));
    QCOMPARE(idx.get(kPhotoId).caption, QStringLiteral("local"));
}

void TstCaptureIndex::ingestDropsScreeningKeysAndServerId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto())));
    CaptureRecord incoming = withRemote(samplePhoto());
    incoming.screened = true;
    incoming.screenState = QStringLiteral("held");
    QVERIFY(idx.ingestRemote(incoming, QByteArrayLiteral("x")));

    const QJsonObject json = readJson(indexPath(tmp.path()))
                                 .value(QStringLiteral("entries"))
                                 .toArray()
                                 .at(0)
                                 .toObject();
    QVERIFY(!json.contains(QStringLiteral("server_id")));
    QCOMPARE(json.value(QStringLiteral("screened")).toBool(), false);
    QVERIFY(json.value(QStringLiteral("screen_state")).toString() != QStringLiteral("held"));

    QJsonObject root = readJson(indexPath(tmp.path()));
    QJsonArray entries = root.value(QStringLiteral("entries")).toArray();
    QJsonObject planted = entries.at(0).toObject();
    planted.insert(QStringLiteral("server_id"), QStringLiteral("pb_xxx"));
    planted.insert(QStringLiteral("screened"), true);
    planted.insert(QStringLiteral("screen_state"), QStringLiteral("held"));
    entries.replace(0, planted);
    root.insert(QStringLiteral("entries"), entries);
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));

    FileCaptureIndex loaded(tmp.path(), platform);
    QVERIFY(loaded.setCaption(kPhotoId, QStringLiteral("y")));
    const QJsonObject saved = readJson(indexPath(tmp.path()))
                                  .value(QStringLiteral("entries"))
                                  .toArray()
                                  .at(0)
                                  .toObject();
    QVERIFY(!saved.contains(QStringLiteral("server_id")));
}

void TstCaptureIndex::recoversUnmatchedJpg()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString rel = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".jpg");
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(rel), QByteArrayLiteral("jpeg")));
    FakePlatformServices platform(kDevice);
    FileCaptureIndex idx(tmp.path(), platform);
    QCOMPARE(idx.listVisible().size(), 1);
    const CaptureRecord row = idx.get(kPhotoId);
    QCOMPARE(row.id, kPhotoId);
    QCOMPARE(row.kind, QStringLiteral("photo"));
    QCOMPARE(row.source, QStringLiteral("app_capture"));
    QCOMPARE(row.scopeKind, QStringLiteral("personal"));
    QCOMPARE(row.backup, QStringLiteral("local_only"));
    QCOMPARE(row.reviewState, QStringLiteral("kept"));
    QCOMPARE(row.offsetSource, QStringLiteral("unknown"));
    QCOMPARE(row.clockConfidence, 0.0);
    QCOMPARE(row.deviceLocalId, kDevice);
    QCOMPARE(row.path, rel);
}

void TstCaptureIndex::recoversVoiceAndVideoAndPairsPoster()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString voiceId = QStringLiteral("c0ffee00-0000-4000-8000-000000000010");
    const QString videoId = QStringLiteral("c0ffee00-0000-4000-8000-000000000011");
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("2026-09-28/") + voiceId
                                               + QStringLiteral(".m4a")),
                     QByteArrayLiteral("aac")));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("2026-09-28/") + videoId
                                               + QStringLiteral(".mp4")),
                     QByteArrayLiteral("mp4")));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("2026-09-28/") + videoId
                                               + QStringLiteral(".poster.jpg")),
                     QByteArrayLiteral("jpg")));
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QCOMPARE(idx.listVisible().size(), 2);
    QCOMPARE(idx.get(voiceId).kind, QStringLiteral("voice"));
    QCOMPARE(idx.get(videoId).kind, QStringLiteral("video"));
    QCOMPARE(idx.get(videoId).poster,
             QStringLiteral("2026-09-28/") + videoId + QStringLiteral(".poster.jpg"));
    QVERIFY(idx.get(videoId + QStringLiteral(".poster")).id.isEmpty());
}

void TstCaptureIndex::nonUuidStemKeepsFilename()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString rel = QStringLiteral("2026-09-27/holiday.jpg");
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(rel), QByteArrayLiteral("jpeg")));
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QCOMPARE(idx.listVisible().size(), 1);
    const CaptureRecord row = idx.listVisible().at(0);
    QVERIFY(!QUuid::fromString(row.id).isNull());
    QVERIFY(row.id != QStringLiteral("holiday"));
    QCOMPARE(row.path, rel);
    QVERIFY(QFile::exists(QDir(tmp.path()).filePath(rel)));
}

void TstCaptureIndex::unknownExtensionIsNotRecovered()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("2026-09-27/notes.txt")),
                     QByteArrayLiteral("txt")));
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(QFile::exists(QDir(tmp.path()).filePath(QStringLiteral("2026-09-27/notes.txt"))));
}

void TstCaptureIndex::noDeviceLocalJsonAfterWrites()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString sibling =
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
            .filePath(QStringLiteral("device_local.json"));
    const bool existed = QFileInfo::exists(sibling);
    const QDateTime beforeStamp = QFileInfo(sibling).lastModified();

    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto())));
    QVERIFY(idx.ingestRemote(withRemote(samplePhoto()), QByteArrayLiteral("x")));
    idx.setNowForTest(QDateTime(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC));
    QVERIFY(idx.confirmTrash(kPhotoId));
    QVERIFY(idx.restore(kPhotoId));

    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(QStringLiteral("device_local.json"))));
    QCOMPARE(QFileInfo::exists(sibling), existed);
    if (existed)
        QCOMPARE(QFileInfo(sibling).lastModified(), beforeStamp);
}

void TstCaptureIndex::sourceTreeDoesNotNameDeviceLocalJson()
{
    QCOMPARE(sourcesUnder(QStringLiteral("client/capture")), QStringList());
    QCOMPARE(sourcesUnder(QStringLiteral("client/platform")), QStringList());
}

void TstCaptureIndex::stubDeviceIdIsStableAndNotFromAFile()
{
    IPlatformServices *a = stubPlatformServices();
    IPlatformServices *b = stubPlatformServices();
    QVERIFY(a);
    QCOMPARE(a, b);
    QVERIFY(!QUuid::fromString(a->deviceId()).isNull());
    QCOMPARE(a->deviceId(), b->deviceId());
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FileCaptureIndex idx(tmp.path(), *a);
    QVERIFY(idx.append(samplePhoto()));
    QCOMPARE(readJson(indexPath(tmp.path())).value(QStringLiteral("device_local_id")).toString(),
             a->deviceId());
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(QStringLiteral("device_local.json"))));
}

void TstCaptureIndex::fakeAppendListsVisible()
{
    FakeCaptureIndex fake;
    QVERIFY(fake.append(samplePhoto()));
    QCOMPARE(fake.listVisible().size(), 1);
    QCOMPARE(fake.listVisible().at(0).id, kPhotoId);
    QCOMPARE(fake.get(kPhotoId).kind, QStringLiteral("photo"));
}

void TstCaptureIndex::appendOnAFileRootFails()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("blocker"));
    QVERIFY(writeRaw(blocker, QByteArrayLiteral("x")));
    FakePlatformServices platform;
    FileCaptureIndex idx(blocker, platform);
    QVERIFY(!idx.append(samplePhoto()));
}

void TstCaptureIndex::appendAssignsIdWhenEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    row.id.clear();
    QVERIFY(idx.append(row));
    QCOMPARE(idx.listVisible().size(), 1);
    QVERIFY(!QUuid::fromString(idx.listVisible().at(0).id).isNull());
    ClockObservation obs = sampleClock();
    obs.id.clear();
    QVERIFY(idx.appendClock(obs));
    QCOMPARE(readJson(indexPath(tmp.path())).value(QStringLiteral("clocks")).toArray().size(),
             1);
}

void TstCaptureIndex::recoversUnmatchedBesideExistingIndex()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex seed(tmp.path(), platform);
    QVERIFY(seed.append(samplePhoto()));
    const QString extra = QStringLiteral("c0ffee00-0000-4000-8000-0000000000aa");
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("2026-09-27/") + extra
                                               + QStringLiteral(".jpg")),
                     QByteArrayLiteral("jpeg")));
    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.listVisible().size(), 2);
    QCOMPARE(loaded.get(extra).kind, QStringLiteral("photo"));
    QCOMPARE(loaded.get(kPhotoId).id, kPhotoId);
}

void TstCaptureIndex::ingestUsesWallDateWhenDayDateEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = withRemote(samplePhoto());
    QVERIFY(idx.append(row));
    row.dayDate.clear();
    row.path.clear();
    QVERIFY(idx.ingestRemote(row, QByteArrayLiteral("jpeg")));
    QVERIFY(idx.get(kPhotoId).path.startsWith(QStringLiteral("2026-09-27/")));
}

void TstCaptureIndex::ingestVoiceAndVideoExtensions()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord voice = withRemote(samplePhoto(), QStringLiteral("remote-voice"));
    voice.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000020");
    voice.kind = QStringLiteral("voice");
    voice.mime = QStringLiteral("audio/mp4");
    QVERIFY(idx.append(voice));
    QVERIFY(idx.ingestRemote(voice, QByteArrayLiteral("aac")));
    QVERIFY(idx.get(voice.id).path.endsWith(QStringLiteral(".m4a")));
    CaptureRecord video = withRemote(samplePhoto(), QStringLiteral("remote-video"));
    video.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000021");
    video.kind = QStringLiteral("video");
    video.mime = QStringLiteral("video/mp4");
    QVERIFY(idx.append(video));
    QVERIFY(idx.ingestRemote(video, QByteArrayLiteral("mp4")));
    QVERIFY(idx.get(video.id).path.endsWith(QStringLiteral(".mp4")));
}

void TstCaptureIndex::blockedMutatorsRefuse()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(writeRaw(indexPath(tmp.path()), QByteArrayLiteral("{ not json")));
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QTest::ignoreMessage(QtWarningMsg, "index_corrupt");
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(!idx.setCaption(kPhotoId, QStringLiteral("x")));
    QVERIFY(!idx.confirmTrash(kPhotoId));
    QVERIFY(!idx.restore(kPhotoId));
    QCOMPARE(idx.purgeExpired(), 0);
    QVERIFY(!idx.ingestRemote(samplePhoto(), QByteArrayLiteral("x")));
    QVERIFY(!idx.appendClock(sampleClock()));
    QVERIFY(!idx.commitFile(samplePhoto(), QByteArrayLiteral("jpeg-bytes"), QByteArray(),
                            QString(), sampleClock()));
}

void TstCaptureIndex::clocksNonArrayIsCorrupt()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("clocks"), QStringLiteral("nope"));
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QTest::ignoreMessage(QtWarningMsg, "index_corrupt");
    QVERIFY(idx.listVisible().isEmpty());
}

void TstCaptureIndex::recoverVideoWithoutPoster()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString videoId = QStringLiteral("c0ffee00-0000-4000-8000-000000000030");
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("2026-09-28/") + videoId
                                               + QStringLiteral(".mp4")),
                     QByteArrayLiteral("mp4")));
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QCOMPARE(idx.get(videoId).kind, QStringLiteral("video"));
    QVERIFY(idx.get(videoId).poster.isEmpty());
}

void TstCaptureIndex::confirmTrashUsesUtcNowByDefault()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    QVERIFY(idx.confirmTrash(kPhotoId));
    const QDateTime after =
        QDateTime::fromString(idx.get(kPhotoId).trashAfter, Qt::ISODate);
    QVERIFY(after.isValid());
    QVERIFY(after > QDateTime::currentDateTimeUtc().addDays(6));
}

void TstCaptureIndex::ingestUsesNowWhenDayAndWallEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    idx.setNowForTest(QDateTime(QDate(2026, 10, 1), QTime(8, 0, 0), QTimeZone::UTC));
    CaptureRecord row = withRemote(samplePhoto());
    QVERIFY(idx.append(row));
    row.dayDate.clear();
    row.wallAt.clear();
    row.path.clear();
    QVERIFY(idx.ingestRemote(row, QByteArrayLiteral("jpeg")));
    QVERIFY(idx.get(kPhotoId).path.startsWith(QStringLiteral("2026-10-01/")));
}

void TstCaptureIndex::skipNonObjectEntries()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex seed(tmp.path(), platform);
    QVERIFY(seed.append(samplePhoto()));
    QJsonObject root = readJson(indexPath(tmp.path()));
    QJsonArray entries = root.value(QStringLiteral("entries")).toArray();
    QJsonArray mixed;
    mixed.append(1);
    mixed.append(entries.at(0));
    root.insert(QStringLiteral("entries"), mixed);
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));
    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.listVisible().size(), 1);
    QCOMPARE(loaded.get(kPhotoId).id, kPhotoId);
}

void TstCaptureIndex::recoveryDoesNotDuplicateIndexedPath()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex seed(tmp.path(), platform);
    QVERIFY(seed.append(samplePhoto()));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(samplePhoto().path), QByteArrayLiteral("jpeg")));
    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.listVisible().size(), 1);
}

void TstCaptureIndex::ingestEmptyRemoteIdIsZero()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    CaptureRecord incoming = samplePhoto();
    incoming.remoteId.clear();
    QVERIFY(!idx.ingestRemote(incoming, QByteArrayLiteral("jpeg")));
    QCOMPARE(idx.listVisible().size(), 1);
}

void TstCaptureIndex::ingestUnknownRemoteIdIsZero()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto(), QStringLiteral("known"))));
    CaptureRecord incoming = withRemote(samplePhoto(), QStringLiteral("unknown"));
    QVERIFY(!idx.ingestRemote(incoming, QByteArrayLiteral("jpeg")));
    QCOMPARE(idx.listVisible().size(), 1);
}

void TstCaptureIndex::ingestEmptyIdWithRemoteKeepsLocalId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto())));
    CaptureRecord row = withRemote(samplePhoto());
    row.id.clear();
    QVERIFY(idx.ingestRemote(row, QByteArrayLiteral("jpeg")));
    QCOMPARE(idx.listVisible().size(), 1);
    QCOMPARE(idx.listVisible().at(0).id, kPhotoId);
}

void TstCaptureIndex::ingestTombstonedRemoteIdIsZero()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = withRemote(samplePhoto());
    QVERIFY(idx.append(row));
    const QDateTime now(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC);
    idx.setNowForTest(now);
    QVERIFY(idx.confirmTrash(kPhotoId));
    idx.setNowForTest(now.addDays(8));
    QCOMPARE(idx.purgeExpired(), 1);
    QCOMPARE(idx.tombstones().size(), 1);
    QVERIFY(!idx.ingestRemote(row, QByteArrayLiteral("jpeg")));
    QVERIFY(idx.listVisible().isEmpty());
}

void TstCaptureIndex::ingestCaptionConflictKeepsLocal()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto())));
    QVERIFY(idx.setCaption(kPhotoId, QStringLiteral("local")));
    CaptureRecord incoming = withRemote(samplePhoto());
    incoming.caption = QStringLiteral("server");
    QVERIFY(idx.ingestRemote(incoming, QByteArrayLiteral("x")));
    QCOMPARE(idx.get(kPhotoId).caption, QStringLiteral("local"));
    QCOMPARE(idx.conflicts().size(), 1);
    QCOMPARE(idx.conflicts().at(0).value(QStringLiteral("field")).toString(),
             QStringLiteral("caption"));
}

void TstCaptureIndex::ingestWrongCreatedByIsZero()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    idx.setAuthedUserId(QStringLiteral("u1"));
    QVERIFY(idx.append(withRemote(samplePhoto())));
    CaptureRecord incoming = withRemote(samplePhoto());
    incoming.createdBy = QStringLiteral("u2");
    QVERIFY(!idx.ingestRemote(incoming, QByteArrayLiteral("jpeg")));
}

void TstCaptureIndex::purgeExpiredWritesTombstone()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto())));
    const QDateTime now(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC);
    idx.setNowForTest(now);
    QVERIFY(idx.confirmTrash(kPhotoId));
    idx.setNowForTest(now.addDays(8));
    QCOMPARE(idx.purgeExpired(), 1);
    QCOMPARE(idx.tombstones().size(), 1);
    QCOMPARE(idx.tombstones().at(0).value(QStringLiteral("id")).toString(), kPhotoId);
    QCOMPARE(idx.tombstones().at(0).value(QStringLiteral("remote_id")).toString(),
             QStringLiteral("remote-1"));
    const QJsonArray stones =
        readJson(indexPath(tmp.path())).value(QStringLiteral("tombstones")).toArray();
    QCOMPARE(stones.size(), 1);
}

void TstCaptureIndex::missingTombstonesKeyIsNotCorrupt()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex seed(tmp.path(), platform);
    QVERIFY(seed.append(samplePhoto()));
    QJsonObject root = readJson(indexPath(tmp.path()));
    root.remove(QStringLiteral("tombstones"));
    root.remove(QStringLiteral("conflicts"));
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));
    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.listVisible().size(), 1);
    QCOMPARE(loaded.tombstones().size(), 0);
}

void TstCaptureIndex::ingestFailsWhenDateFolderIsAFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("2026-09-27")),
                     QByteArrayLiteral("x")));
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto())));
    QVERIFY(!idx.ingestRemote(withRemote(samplePhoto()), QByteArrayLiteral("jpeg")));
}

void TstCaptureIndex::skipNonObjectClocks()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex seed(tmp.path(), platform);
    QVERIFY(seed.append(samplePhoto()));
    QVERIFY(seed.appendClock(sampleClock()));
    QJsonObject root = readJson(indexPath(tmp.path()));
    QJsonArray clocks = root.value(QStringLiteral("clocks")).toArray();
    QJsonArray mixed;
    mixed.append(1);
    mixed.append(clocks.at(0));
    root.insert(QStringLiteral("clocks"), mixed);
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));
    FileCaptureIndex loaded(tmp.path(), platform);
    QVERIFY(loaded.setCaption(kPhotoId, QStringLiteral("x")));
    QCOMPARE(readJson(indexPath(tmp.path())).value(QStringLiteral("clocks")).toArray().size(),
             1);
}

void TstCaptureIndex::purgeSkipsUnparseableTrashAfter()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    idx.setNowForTest(QDateTime(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC));
    QVERIFY(idx.confirmTrash(kPhotoId));
    QJsonObject root = readJson(indexPath(tmp.path()));
    QJsonArray entries = root.value(QStringLiteral("entries")).toArray();
    QJsonObject row = entries.at(0).toObject();
    row.insert(QStringLiteral("trash_after"), QStringLiteral("soon"));
    entries.replace(0, row);
    root.insert(QStringLiteral("entries"), entries);
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));
    FileCaptureIndex loaded(tmp.path(), platform);
    loaded.setNowForTest(QDateTime(QDate(2026, 10, 10), QTime(12, 0, 0), QTimeZone::UTC));
    QCOMPARE(loaded.purgeExpired(), 0);
    QCOMPARE(loaded.get(kPhotoId).reviewState, QStringLiteral("trash"));
}

void TstCaptureIndex::listVisibleReturnsImportedAndAppCaptureTogether()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord app = samplePhoto();
    CaptureRecord imported = samplePhoto();
    imported.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000002");
    imported.source = QStringLiteral("imported");
    imported.path = QStringLiteral("2026-09-27/") + imported.id + QStringLiteral(".jpg");
    imported.importFilename = QStringLiteral("IMG_0001.jpg");
    QVERIFY(idx.append(app));
    QVERIFY(idx.append(imported));
    QCOMPARE(idx.listVisible().size(), 2);
    QCOMPARE(idx.listVisible().at(0).source, QStringLiteral("app_capture"));
    QCOMPARE(idx.listVisible().at(1).source, QStringLiteral("imported"));
}

void TstCaptureIndex::importedIndexJsonStoresNoUrlOrPickedId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    row.source = QStringLiteral("imported");
    row.importFilename = QStringLiteral("IMG_0001.jpg");
    QVERIFY(idx.append(row));
    const QByteArray raw = readRaw(indexPath(tmp.path()));
    const QJsonObject json = QJsonDocument::fromJson(raw)
                                 .object()
                                 .value(QStringLiteral("entries"))
                                 .toArray()
                                 .at(0)
                                 .toObject();
    QVERIFY(!json.contains(QStringLiteral("url")));
    QVERIFY(!json.contains(QStringLiteral("picked_url")));
    QVERIFY(!json.contains(QStringLiteral("picked_id")));
    QVERIFY(!json.contains(QStringLiteral("item_id")));
    QVERIFY(!json.contains(QStringLiteral("media_store_id")));
    QVERIFY(!raw.contains("content://"));
    QVERIFY(!raw.contains("http://"));
    QVERIFY(!raw.contains("https://"));
}

void TstCaptureIndex::coordsNullRoundTrips()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    row.coords = std::nullopt;
    QVERIFY(idx.append(row));
    const QJsonValue coords = readJson(indexPath(tmp.path()))
                                  .value(QStringLiteral("entries"))
                                  .toArray()
                                  .at(0)
                                  .toObject()
                                  .value(QStringLiteral("coords"));
    QVERIFY(coords.isNull());
    FileCaptureIndex loaded(tmp.path(), platform);
    QVERIFY(!loaded.get(kPhotoId).coords.has_value());
}

void TstCaptureIndex::commitFilePosterOkMediaWriteFailsRemovesPoster()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    row.poster = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".poster.jpg");
    const QString mediaAbs = QDir(tmp.path()).filePath(row.path);
    QVERIFY(QDir().mkpath(mediaAbs));
    QVERIFY(writeRaw(QDir(mediaAbs).filePath(QStringLiteral("block")), QByteArrayLiteral("x")));
    QVERIFY(!idx.commitFile(row, QByteArrayLiteral("jpeg-bytes"), QByteArrayLiteral("POSTER"),
                            QString(), sampleClock()));
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(row.poster)));
}

void TstCaptureIndex::commitFileSaveFalseRemovesMediaAndPoster()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.listVisible().isEmpty());
    const QString scratch = JsonFileStore::tempPathFor(indexPath(tmp.path()));
    QVERIFY(QDir().mkpath(scratch));
    QVERIFY(writeRaw(QDir(scratch).filePath(QStringLiteral("block")), QByteArrayLiteral("x")));
    CaptureRecord row = samplePhoto();
    row.poster = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".poster.jpg");
    QVERIFY(!idx.commitFile(row, QByteArrayLiteral("jpeg-bytes"), QByteArrayLiteral("POSTER"),
                            QString(), sampleClock()));
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(row.path)));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(row.poster)));
}

void TstCaptureIndex::commitFileSaveFalseAfterRenameRestoresSrc()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.listVisible().isEmpty());
    const QString src = QDir(tmp.path()).filePath(QStringLiteral("clip.tmp"));
    QVERIFY(writeRaw(src, QByteArrayLiteral("clip")));
    const QString scratch = JsonFileStore::tempPathFor(indexPath(tmp.path()));
    QVERIFY(QDir().mkpath(scratch));
    QVERIFY(writeRaw(QDir(scratch).filePath(QStringLiteral("block")), QByteArrayLiteral("x")));
    CaptureRecord row = samplePhoto();
    row.kind = QStringLiteral("video");
    row.mime = QStringLiteral("video/mp4");
    row.path = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".mp4");
    row.poster = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".poster.jpg");
    row.bytes = QFileInfo(src).size();
    row.sha256 = sha256File(src);
    QVERIFY(!idx.commitFile(row, QByteArray(), QByteArrayLiteral("POSTER"), src, sampleClock()));
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(QFile::exists(src));
    QCOMPARE(readRaw(src), QByteArrayLiteral("clip"));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(row.path)));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(row.poster)));
}

void TstCaptureIndex::commitFilePersistsClockInSameDocument()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    QVERIFY(idx.commitFile(row, QByteArrayLiteral("jpeg-bytes"), QByteArray(), QString(),
                           sampleClock()));
    QCOMPARE(idx.listVisible().size(), 1);
    QCOMPARE(idx.listClocks().size(), 1);
    QCOMPARE(idx.listClocks().at(0).entryId, kPhotoId);
    const QJsonObject doc = readJson(indexPath(tmp.path()));
    QCOMPARE(doc.value(QStringLiteral("entries")).toArray().size(), 1);
    QCOMPARE(doc.value(QStringLiteral("clocks")).toArray().size(), 1);
}

void TstCaptureIndex::commitFileHashesTempBeforeRename()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    const QString src = QDir(tmp.path()).filePath(QStringLiteral("clip.tmp"));
    QVERIFY(writeRaw(src, QByteArrayLiteral("clip")));
    CaptureRecord row = samplePhoto();
    row.kind = QStringLiteral("video");
    row.mime = QStringLiteral("video/mp4");
    row.path = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".mp4");
    row.bytes = QFileInfo(src).size();
    row.sha256 = sha256File(src);
    QCOMPARE(row.sha256, sha256Hex(QByteArrayLiteral("clip")));
    QVERIFY(idx.commitFile(row, QByteArray(), QByteArray(), src, sampleClock()));
    QCOMPARE(idx.get(kPhotoId).sha256, sha256Hex(QByteArrayLiteral("clip")));
    QCOMPARE(idx.get(kPhotoId).bytes, qint64(4));
    QVERIFY(!QFile::exists(src));
    QCOMPARE(readRaw(QDir(tmp.path()).filePath(row.path)), QByteArrayLiteral("clip"));
}

void TstCaptureIndex::commitFileRefusesEmptyMediaAndFillsClockIds()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    QVERIFY(!idx.commitFile(row, QByteArray(), QByteArray(), QString(), sampleClock()));
    QVERIFY(idx.listVisible().isEmpty());
    QVERIFY(sha256File(QString()).isEmpty());
    QVERIFY(sha256File(QDir(tmp.path()).filePath(QStringLiteral("missing.bin"))).isEmpty());

    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("as-file"));
    QVERIFY(writeRaw(blocker, QByteArrayLiteral("x")));
    const QString src = QDir(tmp.path()).filePath(QStringLiteral("clip.tmp"));
    QVERIFY(writeRaw(src, QByteArrayLiteral("clip")));
    row.path = QStringLiteral("as-file/") + kPhotoId + QStringLiteral(".mp4");
    QVERIFY(!idx.commitFile(row, QByteArray(), QByteArray(), src, sampleClock()));
    QVERIFY(QFile::exists(src));

    CaptureRecord posterRow = samplePhoto();
    posterRow.id = QStringLiteral("c0ffee00-0000-4000-8000-0000000000aa");
    posterRow.path = QStringLiteral("2026-09-27/") + posterRow.id + QStringLiteral(".jpg");
    posterRow.poster = QStringLiteral("as-file/") + posterRow.id + QStringLiteral(".poster.jpg");
    QVERIFY(!idx.commitFile(posterRow, QByteArrayLiteral("jpeg-bytes"), QByteArrayLiteral("POSTER"),
                            QString(), sampleClock()));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(posterRow.path)));

    row = samplePhoto();
    ClockObservation clock;
    QVERIFY(idx.commitFile(row, QByteArrayLiteral("jpeg-bytes"), QByteArray(), QString(), clock));
    QCOMPARE(idx.listClocks().size(), 1);
    QVERIFY(!idx.listClocks().at(0).id.isEmpty());
    QCOMPARE(idx.listClocks().at(0).entryId, kPhotoId);
}

void TstCaptureIndex::fakeCommitFileFailNextAppendRollsBack()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeCaptureIndex fake;
    fake.root = tmp.path();
    fake.failNextAppend = true;
    CaptureRecord row = samplePhoto();
    row.poster = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".poster.jpg");
    QVERIFY(!fake.commitFile(row, QByteArrayLiteral("jpeg-bytes"), QByteArrayLiteral("POSTER"),
                             QString(), sampleClock()));
    QVERIFY(fake.listVisible().isEmpty());
    QVERIFY(fake.listClocks().isEmpty());
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(row.path)));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(row.poster)));
}

void TstCaptureIndex::promotionRefusesUnscreenedAndScanDoesNotScreen()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    row.source = QStringLiteral("imported");
    row.importRoute = QStringLiteral("scan");
    row.screenState = QStringLiteral("unscreened");
    row.screened = false;
    row.scopeKind = QStringLiteral("personal");
    QVERIFY(idx.append(row));
    QVERIFY(!idx.canPromote(kPhotoId));
    CaptureRecord screened = samplePhoto();
    screened.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000099");
    screened.screenState = QStringLiteral("screened");
    QVERIFY(idx.append(screened));
    QVERIFY(idx.canPromote(screened.id));
    QVERIFY(!idx.canPromote(QStringLiteral("missing")));
}

void TstCaptureIndex::aScreenedVerdictRoundTripsWithTheModelItWasTakenUnder()
{
    // Brief 19 PR 6, K10. The verdict is persisted on the device, and it carries
    // the three-part key of the model that took it. Without the key a stored
    // verdict has nothing to be invalidated against, which is the one reason PR
    // 5 refused to write one at all.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    {
        FileCaptureIndex idx(tmp.path(), platform);
        CaptureRecord row = samplePhoto();
        QVERIFY(idx.append(row));

        ScreenVerdict verdict;
        verdict.outcome = ScreenOutcome::HeldBack;
        verdict.classified = true;
        verdict.categories = {ScreenCategory::Document, ScreenCategory::Screenshot};
        screenApplyWorstWins(verdict);
        verdict.model.modelId = QStringLiteral("clip_vision_int8");
        verdict.model.modelSha256 = QString(64, QLatin1Char('a'));
        verdict.model.promptsVersion = QStringLiteral("2026.09.1");
        QVERIFY(idx.setScreenVerdict(kPhotoId, verdict));

        // Brief 15's own screening fields are the state this closes: nothing had
        // ever written them, so canPromote() was false for every row that ever
        // existed. A held-back item is still not promotable.
        QVERIFY(!idx.canPromote(kPhotoId));
    }

    FileCaptureIndex reopened(tmp.path(), platform);
    const CaptureRecord back = reopened.get(kPhotoId);
    QVERIFY(back.screen.has_value());
    QCOMPARE(back.screen->outcome, ScreenOutcome::HeldBack);
    QCOMPARE(back.screen->classified, true);
    QCOMPARE(back.screen->reason.has_value(), true);
    QCOMPARE(*back.screen->reason, ScreenCategory::Document);
    QCOMPARE(back.screen->model.modelId, QStringLiteral("clip_vision_int8"));
    QCOMPARE(back.screen->model.modelSha256, QString(64, QLatin1Char('a')));
    QCOMPARE(back.screen->model.promptsVersion, QStringLiteral("2026.09.1"));
    QVERIFY(back.screen->model.isComplete());
    QCOMPARE(back.screened, true);
    QCOMPARE(back.screenState, QStringLiteral("held_back"));

    // A proposed item is the one shape canPromote() was always asking about.
    ScreenVerdict clean;
    clean.outcome = ScreenOutcome::Proposed;
    clean.classified = true;
    clean.model = back.screen->model;
    QVERIFY(reopened.setScreenVerdict(kPhotoId, clean));
    QVERIFY(reopened.canPromote(kPhotoId));
    QCOMPARE(reopened.get(kPhotoId).screenState, QStringLiteral("screened"));
}

void TstCaptureIndex::aVerdictThatContradictsItselfReadsBackHeldBackAndNotPromotable()
{
    // Review round 1. Two facts about the same decision live on the row: the
    // verdict under `screen`, and the Brief 15 `screened` / `screen_state` pair
    // that canPromote() reads. The loader already refuses a Proposed verdict
    // that carries a category - and refused it while leaving `screen_state`
    // saying `screened`, so the row read as held back and promotable at the
    // same time. Whichever of the two a later caller believed decided whether
    // the item could be shared.
    //
    // The pair is derived from the verdict on the way in now, by the same
    // function that derives it on the way out, so there is one home for the
    // rule and no way for the two to disagree. A Proposed verdict that nothing
    // classified is the same contradiction as a Proposed verdict that fired:
    // ScreeningService can produce neither, so a file carrying one was written
    // by something else, and something else is not a reason to call an item
    // clean.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;

    ScreenModelKey key;
    key.modelId = QStringLiteral("clip_vision_int8");
    key.modelSha256 = QString(64, QLatin1Char('d'));
    key.promptsVersion = QStringLiteral("2026.09.1");

    CaptureRecord second = samplePhoto();
    second.id = QStringLiteral("c0ffee00-0000-4000-8000-0000000000b2");
    {
        FileCaptureIndex idx(tmp.path(), platform);
        QVERIFY(idx.append(samplePhoto()));
        QVERIFY(idx.append(second));

        // Proposed, and nothing ever classified it.
        ScreenVerdict unclassified;
        unclassified.outcome = ScreenOutcome::Proposed;
        unclassified.classified = false;
        unclassified.model = key;
        QVERIFY(idx.setScreenVerdict(kPhotoId, unclassified));

        // Proposed, and a category fired.
        ScreenVerdict contradictory;
        contradictory.outcome = ScreenOutcome::Proposed;
        contradictory.classified = true;
        contradictory.categories = {ScreenCategory::Medical};
        contradictory.model = key;
        QVERIFY(idx.setScreenVerdict(second.id, contradictory));
    }

    FileCaptureIndex reopened(tmp.path(), platform);
    for (const QString &id : {kPhotoId, second.id}) {
        const CaptureRecord back = reopened.get(id);
        QVERIFY2(back.screen.has_value(), qPrintable(id));
        QCOMPARE(back.screen->outcome, ScreenOutcome::HeldBack);
        // The pair follows the verdict, so nothing reads this row as shareable.
        QCOMPARE(back.screenState, QStringLiteral("held_back"));
        QCOMPARE(back.screened, true);
        QVERIFY(!reopened.canPromote(id));
    }
}

void TstCaptureIndex::aVerdictOnARowThatIsNotThereWritesNothing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    ScreenVerdict verdict;
    verdict.model.modelId = QStringLiteral("m");
    verdict.model.modelSha256 = QString(64, QLatin1Char('b'));
    verdict.model.promptsVersion = QStringLiteral("v");
    QVERIFY(!idx.setScreenVerdict(QStringLiteral("missing"), verdict));
    QVERIFY(!idx.setScreenVerdict(QString(), verdict));
    QVERIFY(!idx.get(kPhotoId).screen.has_value());
}

void TstCaptureIndex::aBatchOfVerdictsIsOneWriteAndSkipsWhatIsNotThere()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord second = samplePhoto();
    second.id = QStringLiteral("c0ffee00-0000-4000-8000-0000000000a1");
    QVERIFY(idx.append(samplePhoto()));
    QVERIFY(idx.append(second));

    ScreenVerdict held;
    held.classified = true;
    held.categories = {ScreenCategory::Medical};
    screenApplyWorstWins(held);
    held.model.modelId = QStringLiteral("m");
    held.model.modelSha256 = QString(64, QLatin1Char('c'));
    held.model.promptsVersion = QStringLiteral("v1");
    ScreenVerdict clean;
    clean.outcome = ScreenOutcome::Proposed;
    clean.classified = true;
    clean.model = held.model;

    QCOMPARE(idx.setScreenVerdicts({{kPhotoId, held},
                                    {QStringLiteral("missing"), clean},
                                    {second.id, clean}}),
             2);
    QCOMPARE(idx.get(kPhotoId).screenState, QStringLiteral("held_back"));
    QCOMPARE(idx.get(second.id).screenState, QStringLiteral("screened"));
    QVERIFY(idx.canPromote(second.id));

    // Nothing to write is not a write.
    QCOMPARE(idx.setScreenVerdicts({}), 0);
    QCOMPARE(idx.setScreenVerdicts({{QStringLiteral("missing"), clean}}), 0);

    // An index with no root does no I/O at all, batch included.
    FakePlatformServices emptyPlatform;
    FileCaptureIndex empty(QString(), emptyPlatform);
    QCOMPARE(empty.setScreenVerdicts({{kPhotoId, clean}}), 0);
    QVERIFY(!empty.setScreenVerdict(kPhotoId, clean));
}

void TstCaptureIndex::ingestTakesRemoteCaptionWhenLocalEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(withRemote(samplePhoto())));
    CaptureRecord incoming = withRemote(samplePhoto());
    incoming.caption = QStringLiteral("server");
    QVERIFY(idx.ingestRemote(incoming, QByteArrayLiteral("x")));
    QCOMPARE(idx.get(kPhotoId).caption, QStringLiteral("server"));
    QCOMPARE(idx.conflicts().size(), 0);
}

void TstCaptureIndex::recoverSkipsTombstonedStem()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    const QDateTime now(QDate(2026, 9, 27), QTime(12, 0), QTimeZone::UTC);
    idx.setNowForTest(now);
    QVERIFY(idx.confirmTrash(kPhotoId));
    idx.setNowForTest(now.addDays(8));
    QCOMPARE(idx.purgeExpired(), 1);
    QCOMPARE(idx.tombstones().size(), 1);
    const QString rel = QStringLiteral("2026-09-27/") + kPhotoId + QStringLiteral(".jpg");
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(rel), QByteArrayLiteral("jpeg")));
    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.listVisible().size(), 0);
    QCOMPARE(loaded.tombstones().size(), 1);
}

void TstCaptureIndex::conflictsNonObjectIsSkipped()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex seed(tmp.path(), platform);
    QVERIFY(seed.append(samplePhoto()));
    QJsonObject root = readJson(indexPath(tmp.path()));
    QJsonArray conflicts;
    conflicts.append(QStringLiteral("skip"));
    QJsonObject row;
    row.insert(QStringLiteral("field"), QStringLiteral("caption"));
    conflicts.append(row);
    root.insert(QStringLiteral("conflicts"), conflicts);
    QVERIFY(writeRaw(indexPath(tmp.path()), QJsonDocument(root).toJson()));
    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.conflicts().size(), 1);
}

class BareCaptureIndex : public CaptureIndex
{
public:
    bool append(const CaptureRecord &) override { return false; }
    bool appendClock(const ClockObservation &) override { return false; }
    bool commitFile(CaptureRecord, const QByteArray &, const QByteArray &,
                    const QString &, const ClockObservation &) override
    {
        return false;
    }
    QVector<ClockObservation> listClocks() const override { return {}; }
    bool setBackupState(const QString &, const QString &) override { return false; }
    QVector<CaptureRecord> listVisible() const override { return {}; }
    QVector<CaptureRecord> listTrash() const override { return {}; }
    CaptureRecord get(const QString &) const override { return {}; }
    bool setCaption(const QString &, const QString &) override { return false; }
    bool setTranscript(const QString &, const QString &) override { return false; }
    bool setScreenVerdict(const QString &, const ScreenVerdict &) override { return false; }
    bool confirmTrash(const QString &) override { return false; }
    bool restore(const QString &) override { return false; }
    int purgeExpired() override { return 0; }
    bool ingestRemote(const CaptureRecord &, const QByteArray &) override { return false; }
    bool canPromote(const QString &) const override { return false; }
};

void TstCaptureIndex::baseIndexDefaultsAreEmpty()
{
    BareCaptureIndex bare;
    QVERIFY(bare.mediaRoot().isEmpty());
    QVERIFY(!bare.isProtected(QStringLiteral("x")));
    QVERIFY(bare.tombstones().isEmpty());
    QVERIFY(bare.conflicts().isEmpty());
    // The base default does not promise rollback: it simply refuses to
    // decide anything, so this compiles and this assertion holds.
    QVERIFY(!bare.setBackupState(QStringLiteral("x"), QStringLiteral("uploaded")));
    QCOMPARE(bare.setBackupStates({{QStringLiteral("x"), QStringLiteral("uploaded")}}), 0);
}

void TstCaptureIndex::setBackupStatePersistsAndRoundTrips()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));

    QVERIFY(idx.setBackupState(kPhotoId, QStringLiteral("uploaded")));
    QCOMPARE(idx.get(kPhotoId).backup, QStringLiteral("uploaded"));
    QCOMPARE(readJson(indexPath(tmp.path())).value(QStringLiteral("entries"))
                 .toArray()
                 .at(0)
                 .toObject()
                 .value(QStringLiteral("backup"))
                 .toString(),
             QStringLiteral("uploaded"));

    FileCaptureIndex loaded(tmp.path(), platform);
    QCOMPARE(loaded.get(kPhotoId).backup, QStringLiteral("uploaded"));
}

void TstCaptureIndex::setBackupStateRefusesMissingAndBlocked()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));

    QVERIFY(!idx.setBackupState(QStringLiteral("missing"), QStringLiteral("uploaded")));

    const QString scratch = JsonFileStore::tempPathFor(indexPath(tmp.path()));
    QVERIFY(QDir().mkpath(scratch));
    QVERIFY(writeRaw(QDir(scratch).filePath(QStringLiteral("block")), QByteArrayLiteral("x")));
    // No such row and no room to write: both are false.
    QVERIFY(!idx.setBackupState(kPhotoId, QStringLiteral("uploaded")));
    QCOMPARE(idx.get(kPhotoId).backup, QStringLiteral("local_only"));
}

void TstCaptureIndex::setBackupStatesIsOneWriteAndSkipsMissing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    CaptureRecord second = samplePhoto();
    second.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000002");
    second.path = QStringLiteral("2026-09-27/") + second.id + QStringLiteral(".jpg");
    QVERIFY(idx.append(second));

    const QVector<QPair<QString, QString>> states = {
        {QStringLiteral("missing"), QStringLiteral("uploaded")},
        {kPhotoId, QStringLiteral("uploaded")},
        {QStringLiteral("c0ffee00-0000-4000-8000-000000000002"), QStringLiteral("pending")},
    };
    QCOMPARE(idx.setBackupStates(states), 2);
    QCOMPARE(idx.get(kPhotoId).backup, QStringLiteral("uploaded"));
    QCOMPARE(idx.get(QStringLiteral("c0ffee00-0000-4000-8000-000000000002")).backup,
             QStringLiteral("pending"));
}

void TstCaptureIndex::setBackupStateSaveFailureLeavesLocalOnlyInMemoryAndOnDisk()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));

    const QString scratch = JsonFileStore::tempPathFor(indexPath(tmp.path()));
    QVERIFY(QDir().mkpath(scratch));
    QVERIFY(writeRaw(QDir(scratch).filePath(QStringLiteral("block")), QByteArrayLiteral("x")));

    QVERIFY(!idx.setBackupState(kPhotoId, QStringLiteral("uploaded")));
    QCOMPARE(idx.get(kPhotoId).backup, QStringLiteral("local_only"));
    QCOMPARE(readJson(indexPath(tmp.path())).value(QStringLiteral("entries"))
                 .toArray()
                 .at(0)
                 .toObject()
                 .value(QStringLiteral("backup"))
                 .toString(),
             QStringLiteral("local_only"));
}

void TstCaptureIndex::setBackupStatesSaveFailureLeavesAllLocalOnly()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    QVERIFY(idx.append(samplePhoto()));
    CaptureRecord second = samplePhoto();
    second.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000002");
    second.path = QStringLiteral("2026-09-27/") + second.id + QStringLiteral(".jpg");
    QVERIFY(idx.append(second));

    const QString scratch = JsonFileStore::tempPathFor(indexPath(tmp.path()));
    QVERIFY(QDir().mkpath(scratch));
    QVERIFY(writeRaw(QDir(scratch).filePath(QStringLiteral("block")), QByteArrayLiteral("x")));

    QCOMPARE(idx.setBackupStates({{kPhotoId, QStringLiteral("uploaded")},
                                  {QStringLiteral("c0ffee00-0000-4000-8000-000000000002"),
                                   QStringLiteral("pending")}}),
             0);
    QCOMPARE(idx.get(kPhotoId).backup, QStringLiteral("local_only"));
    QCOMPARE(idx.get(QStringLiteral("c0ffee00-0000-4000-8000-000000000002")).backup,
             QStringLiteral("local_only"));
}



void TstCaptureIndex::setTranscriptAndEmptyReviewRoundTrip()
{
    FakePlatformServices emptyPlatform;
    FileCaptureIndex empty(QString(), emptyPlatform);
    QVERIFY(!empty.setTranscript(QStringLiteral("missing"), QStringLiteral("x")));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    row.reviewState.clear();
    QVERIFY(idx.append(row));
    QCOMPARE(idx.get(kPhotoId).reviewState, QStringLiteral("kept"));
    QCOMPARE(idx.purgeExpired(), 0);
    QVERIFY(idx.setTranscript(kPhotoId, QStringLiteral(" harbour tour ")));
    QCOMPARE(idx.get(kPhotoId).transcript, QStringLiteral("harbour tour"));
    QVERIFY(!idx.setTranscript(QStringLiteral("missing"), QStringLiteral("x")));

    ClockObservation anchor;
    anchor.rowKind = QStringLiteral("anchor");
    anchor.bootId = QStringLiteral("b7f2c1d0-0000-4000-8000-000000000001");
    anchor.shipOffsetMin = -180;
    QVERIFY(idx.appendClock(anchor));
    const QVector<ClockObservation> clocks = idx.listClocks();
    QVERIFY(clocks.size() >= 1);
    bool sawOffset = false;
    for (const ClockObservation &obs : clocks) {
        if (obs.rowKind == QLatin1String("anchor") && obs.shipOffsetMin.has_value())
            sawOffset = true;
    }
    QVERIFY(sawOffset);

    CaptureRecord commit = samplePhoto();
    commit.id.clear();
    commit.reviewState.clear();
    commit.path = QStringLiteral("2026-09-27/new.jpg");
    QVERIFY(idx.commitFile(commit, QByteArrayLiteral("jpeg-bytes"), QByteArray(), QString(),
                             sampleClock()));

    CaptureRecord remoteRow = withRemote(samplePhoto());
    QVERIFY(idx.append(remoteRow));
    CaptureRecord incoming = remoteRow;
    incoming.reviewState.clear();
    incoming.caption = QStringLiteral("server");
    QVERIFY(idx.ingestRemote(incoming, QByteArrayLiteral("x")));
}

void TstCaptureIndex::widePhotoIsTurnedOnce()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    QImage wide(4, 2, QImage::Format_RGB32);
    wide.fill(Qt::red);
    wide.setPixel(3, 1, qRgb(0, 0, 255));
    QByteArray jpeg;
    QBuffer buf(&jpeg);
    QVERIFY(buf.open(QIODevice::WriteOnly));
    QVERIFY(wide.save(&buf, "JPEG", 92));
    buf.close();

    {
        FileCaptureIndex idx(tmp.path(), platform);
        CaptureRecord row = samplePhoto();
        QVERIFY(idx.commitFile(row, jpeg, QByteArray(), QString(), sampleClock()));
    }
    const QString indexPath = QDir(tmp.path()).filePath(QStringLiteral("index.json"));
    QFile indexFile(indexPath);
    QVERIFY(indexFile.open(QIODevice::ReadOnly));
    QJsonObject body = QJsonDocument::fromJson(indexFile.readAll()).object();
    indexFile.close();
    QJsonArray entries = body.value(QStringLiteral("entries")).toArray();
    QVERIFY(!entries.isEmpty());
    QJsonObject entry = entries.at(0).toObject();
    entry.insert(QStringLiteral("pixels_upright"), false);
    entry.insert(QStringLiteral("hold_baked"), false);
    entries.replace(0, entry);
    body.insert(QStringLiteral("entries"), entries);
    QVERIFY(indexFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    indexFile.write(QJsonDocument(body).toJson(QJsonDocument::Compact));
    indexFile.close();

    FileCaptureIndex again(tmp.path(), platform);
    QCOMPARE(again.repairSidewaysLandscapes(), 1);
    QCOMPARE(again.repairSidewaysLandscapes(), 0);
    const QImage turned(QDir(tmp.path()).filePath(samplePhoto().path));
    QVERIFY(!turned.isNull());
    QVERIFY(turned.height() > turned.width());
    QCOMPARE(again.get(kPhotoId).pixelsUpright, true);
}

void TstCaptureIndex::importedPhotoIsMarkedUprightWithoutADecode()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    {
        FileCaptureIndex idx(tmp.path(), platform);
        CaptureRecord row = samplePhoto();
        QVERIFY(idx.commitFile(row, jpegOf(QImage(2, 2, QImage::Format_RGB32)),
                                QByteArray(), QString(), sampleClock()));
    }
    const QString indexPath = QDir(tmp.path()).filePath(QStringLiteral("index.json"));
    QFile indexFile(indexPath);
    QVERIFY(indexFile.open(QIODevice::ReadOnly));
    QJsonObject body = QJsonDocument::fromJson(indexFile.readAll()).object();
    indexFile.close();
    QJsonArray entries = body.value(QStringLiteral("entries")).toArray();
    QVERIFY(!entries.isEmpty());
    QJsonObject entry = entries.at(0).toObject();
    entry.insert(QStringLiteral("source"), QStringLiteral("imported"));
    entry.insert(QStringLiteral("pixels_upright"), false);
    entry.insert(QStringLiteral("hold_baked"), false);
    entries.replace(0, entry);
    body.insert(QStringLiteral("entries"), entries);
    QVERIFY(indexFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    indexFile.write(QJsonDocument(body).toJson(QJsonDocument::Compact));
    indexFile.close();

    FileCaptureIndex again(tmp.path(), platform);
    QCOMPARE(again.repairSidewaysLandscapes(), 0);
    QCOMPARE(again.get(kPhotoId).source, QStringLiteral("imported"));
    QCOMPARE(again.get(kPhotoId).pixelsUpright, true);
    QCOMPARE(again.get(kPhotoId).holdBaked, true);
}

void TstCaptureIndex::anEmptyRootRefusesTheRepairAndTheBackupWrite()
{
    FakePlatformServices platform(kDevice);
    FileCaptureIndex idx(QString(), platform);
    QCOMPARE(idx.repairSidewaysLandscapes(), 0);
    QCOMPARE(idx.fillEmptyPlaces(44.6, -63.5, QStringLiteral("Halifax")), 0);
    QVERIFY(!idx.setBackupState(kPhotoId, QStringLiteral("uploaded")));
    QCOMPARE(idx.setBackupStates({{kPhotoId, QStringLiteral("uploaded")}}), 0);
}

void TstCaptureIndex::aMissingPhotoFileIsLeftUnmarked()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    QString rel;
    {
        FileCaptureIndex idx(tmp.path(), platform);
        CaptureRecord row = samplePhoto();
        QVERIFY(idx.commitFile(row, jpegOf(QImage(2, 2, QImage::Format_RGB32)),
                                QByteArray(), QString(), sampleClock()));
        rel = idx.get(kPhotoId).path;
    }
    QVERIFY(QFile::remove(QDir(tmp.path()).filePath(rel)));
    const QString indexPath = QDir(tmp.path()).filePath(QStringLiteral("index.json"));
    QFile indexFile(indexPath);
    QVERIFY(indexFile.open(QIODevice::ReadOnly));
    QJsonObject body = QJsonDocument::fromJson(indexFile.readAll()).object();
    indexFile.close();
    QJsonArray entries = body.value(QStringLiteral("entries")).toArray();
    QJsonObject entry = entries.at(0).toObject();
    entry.insert(QStringLiteral("pixels_upright"), false);
    entry.insert(QStringLiteral("hold_baked"), false);
    entries.replace(0, entry);
    body.insert(QStringLiteral("entries"), entries);
    QVERIFY(indexFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    indexFile.write(QJsonDocument(body).toJson(QJsonDocument::Compact));
    indexFile.close();

    FileCaptureIndex again(tmp.path(), platform);
    QCOMPARE(again.repairSidewaysLandscapes(), 0);
    QCOMPARE(again.get(kPhotoId).pixelsUpright, false);
    QCOMPARE(again.get(kPhotoId).holdBaked, false);
}

void TstCaptureIndex::aNoteIsNotGivenTheGpsPlace()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    {
        FileCaptureIndex idx(tmp.path(), platform);
        CaptureRecord row = samplePhoto();
        row.coords.reset();
        row.placeName.clear();
        QVERIFY(idx.commitFile(row, jpegOf(QImage(2, 2, QImage::Format_RGB32)),
                                QByteArray(), QString(), sampleClock()));
    }
    const QString indexPath = QDir(tmp.path()).filePath(QStringLiteral("index.json"));
    QFile indexFile(indexPath);
    QVERIFY(indexFile.open(QIODevice::ReadOnly));
    QJsonObject body = QJsonDocument::fromJson(indexFile.readAll()).object();
    indexFile.close();
    QJsonArray entries = body.value(QStringLiteral("entries")).toArray();
    QJsonObject entry = entries.at(0).toObject();
    entry.insert(QStringLiteral("kind"), QStringLiteral("note"));
    entry.remove(QStringLiteral("coords"));
    entry.insert(QStringLiteral("place_name"), QString());
    entries.replace(0, entry);
    body.insert(QStringLiteral("entries"), entries);
    QVERIFY(indexFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    indexFile.write(QJsonDocument(body).toJson(QJsonDocument::Compact));
    indexFile.close();

    FileCaptureIndex again(tmp.path(), platform);
    QCOMPARE(again.fillEmptyPlaces(44.6, -63.5, QStringLiteral("Halifax")), 0);
    QVERIFY(again.get(kPhotoId).placeName.isEmpty());
    QCOMPARE(again.setBackupStates({{QStringLiteral("missing-id"), QStringLiteral("uploaded")}}), 0);
    QCOMPARE(again.get(kPhotoId).backup, QStringLiteral("local_only"));
}

void TstCaptureIndex::newTakePersistsCaptureHoldDegrees()
{
    // The capture-time display hold is the discriminator we can trust for a
    // take this build captures: record the phone's orientation at capture so a
    // new take carries it going forward. Historical tall files stay unmarked
    // (hold_degrees absent -> 0) and are never turned.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    const QByteArray jpeg = jpegOf(tallProbe());
    {
        FileCaptureIndex idx(tmp.path(), platform);
        CaptureRecord row = samplePhoto();
        row.holdDegrees = 90;
        QVERIFY(idx.commitFile(row, jpeg, QByteArray(), QString(), sampleClock()));
    }
    {
        FileCaptureIndex idx(tmp.path(), platform);
        QCOMPARE(idx.get(kPhotoId).holdDegrees, 90);
    }
    const QJsonObject entry = readJson(indexPath(tmp.path()))
        .value(QStringLiteral("entries")).toArray().at(0).toObject();
    QCOMPARE(entry.value(QStringLiteral("hold_degrees")).toInt(), 90);
    QVERIFY(entry.contains(QStringLiteral("hold_degrees")));
}

void TstCaptureIndex::uprightPortraitIsNotTurned()
{
    // Guard: an upright portrait is a tall buffer whose stored bytes and
    // ledger state are identical to a portrait-shaped sideways landscape, and
    // it must never be rotated onto its side. No byte or ledger signal
    // separates the two, so the honest repair does not turn every tall JPEG.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    const QByteArray jpeg = jpegOf(tallProbe());
    {
        FileCaptureIndex idx(tmp.path(), platform);
        QVERIFY(idx.commitFile(samplePhoto(), jpeg, QByteArray(), QString(),
                               sampleClock()));
    }
    QJsonObject fields;
    fields.insert(QStringLiteral("pixels_upright"), false);
    fields.insert(QStringLiteral("hold_baked"), false);
    QVERIFY(patchFirstEntry(tmp.path(), fields));

    FileCaptureIndex again(tmp.path(), platform);
    QCOMPARE(again.repairSidewaysLandscapes(), 0);
    const QImage stayed(QDir(tmp.path()).filePath(samplePhoto().path));
    QVERIFY(!stayed.isNull());
    QVERIFY(stayed.height() > stayed.width());
}

void TstCaptureIndex::tallUnmarkedPortraitStaysTall()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    const QByteArray jpeg = jpegOf(tallProbe());
    QVERIFY(!jpeg.isEmpty());
    {
        FileCaptureIndex idx(tmp.path(), platform);
        QVERIFY(idx.commitFile(samplePhoto(), jpeg, QByteArray(), QString(), sampleClock()));
    }
    QJsonObject fields;
    fields.insert(QStringLiteral("pixels_upright"), false);
    fields.insert(QStringLiteral("hold_baked"), false);
    QVERIFY(patchFirstEntry(tmp.path(), fields));

    FileCaptureIndex again(tmp.path(), platform);
    QCOMPARE(again.repairSidewaysLandscapes(), 0);
    QCOMPARE(again.repairSidewaysLandscapes(), 0);
    const QImage stayed(QDir(tmp.path()).filePath(samplePhoto().path));
    QVERIFY(!stayed.isNull());
    QVERIFY(stayed.height() > stayed.width());
    QCOMPARE(again.get(kPhotoId).pixelsUpright, true);
}

void TstCaptureIndex::uprightPortraitBeforeHoldBakeStaysTall()
{
    // Display 0 adds no extra turn, so a portrait hold from before the bake
    // is already upright and taller than wide. The capture EXIF is still the
    // encoder's APP1. That is not a sideways landscape.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    const QByteArray jpeg = withCaptureExif(jpegOf(tallProbe()));
    QVERIFY(jpeg.contains("Exif"));
    {
        FileCaptureIndex idx(tmp.path(), platform);
        CaptureRecord row = samplePhoto();
        row.wallAt = QStringLiteral("2026-09-26T12:00:00-04:00");
        QVERIFY(idx.commitFile(row, jpeg, QByteArray(), QString(), sampleClock()));
    }
    QJsonObject fields;
    fields.insert(QStringLiteral("pixels_upright"), true);
    fields.insert(QStringLiteral("hold_baked"), false);
    fields.insert(QStringLiteral("wall_at"), QStringLiteral("2026-09-26T12:00:00-04:00"));
    QVERIFY(patchFirstEntry(tmp.path(), fields));

    FileCaptureIndex again(tmp.path(), platform);
    QCOMPARE(again.repairSidewaysLandscapes(), 0);
    const QImage stayed(QDir(tmp.path()).filePath(samplePhoto().path));
    QVERIFY(!stayed.isNull());
    QVERIFY(stayed.height() > stayed.width());
}

void TstCaptureIndex::rewrittenTallCaptureIsLeftAlone()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    const QByteArray jpeg = jpegOf(tallProbe());
    QVERIFY(!jpeg.contains("Exif"));
    {
        FileCaptureIndex idx(tmp.path(), platform);
        QVERIFY(idx.commitFile(samplePhoto(), jpeg, QByteArray(), QString(), sampleClock()));
    }
    QJsonObject fields;
    fields.insert(QStringLiteral("pixels_upright"), true);
    fields.insert(QStringLiteral("hold_baked"), false);
    fields.insert(QStringLiteral("wall_at"), QStringLiteral("2026-09-26T12:00:00-04:00"));
    QVERIFY(patchFirstEntry(tmp.path(), fields));

    FileCaptureIndex again(tmp.path(), platform);
    QCOMPARE(again.repairSidewaysLandscapes(), 0);
    const QImage stayed(QDir(tmp.path()).filePath(samplePhoto().path));
    QVERIFY(!stayed.isNull());
    QVERIFY(stayed.height() > stayed.width());
}

void TstCaptureIndex::portraitCommittedAfterHoldBakeStaysTall()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    const QByteArray jpeg = withCaptureExif(jpegOf(tallProbe()));
    {
        FileCaptureIndex idx(tmp.path(), platform);
        QVERIFY(idx.commitFile(samplePhoto(), jpeg, QByteArray(), QString(), sampleClock()));
    }
    QJsonObject fields;
    fields.insert(QStringLiteral("pixels_upright"), true);
    fields.insert(QStringLiteral("hold_baked"), false);
    QVERIFY(patchFirstEntry(tmp.path(), fields));

    FileCaptureIndex again(tmp.path(), platform);
    QCOMPARE(again.repairSidewaysLandscapes(), 0);
    const QImage stayed(QDir(tmp.path()).filePath(samplePhoto().path));
    QVERIFY(!stayed.isNull());
    QVERIFY(stayed.height() > stayed.width());
}

void TstCaptureIndex::emptyPlaceTakesTheGpsFix()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform(kDevice);
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row = samplePhoto();
    row.coords.reset();
    row.placeName.clear();
    QVERIFY(idx.commitFile(row, QByteArrayLiteral("jpeg-bytes"), QByteArray(), QString(),
                           sampleClock()));
    QCOMPARE(idx.fillEmptyPlaces(41.5, -70.9, QStringLiteral("Boston, Massachusetts")), 1);
    QCOMPARE(idx.fillEmptyPlaces(1, 2, QStringLiteral("Nowhere")), 0);
    QCOMPARE(idx.get(kPhotoId).placeName, QStringLiteral("Boston, Massachusetts"));
    QVERIFY(idx.get(kPhotoId).coords.has_value());
    QCOMPARE(idx.get(kPhotoId).coords->lat, 41.5);
}

void TstCaptureIndex::wireJsonCarriesExactlyTheAllowListAndNeverScreening()
{
    // Step 4.7. The wire row is not the ledger row: the serializer may emit
    // the allow-list and nothing else, so the screening trio cannot ride
    // along no matter what the row carries. Set all three, plus the optional
    // offset, and demand the key set answer the allow-list exactly.
    CaptureRecord row = samplePhoto();
    row.screened = true;
    row.screenState = QStringLiteral("screened");
    ScreenVerdict verdict;
    verdict.outcome = ScreenOutcome::Proposed;
    verdict.classified = true;
    verdict.model.modelId = QStringLiteral("test-model");
    verdict.model.modelSha256 = QStringLiteral("sha");
    verdict.model.promptsVersion = QStringLiteral("v1");
    row.screen = verdict;
    row.shipOffsetMin = -180;

    const std::optional<QJsonObject> wire = captureWireJson(row);
    QVERIFY(wire.has_value());

    QStringList keys = wire->keys();
    keys.sort();
    QStringList allowed = captureWireAllowList();
    allowed.sort();
    QCOMPARE(keys, allowed);

    QVERIFY(!wire->contains(QStringLiteral("screen")));
    QVERIFY(!wire->contains(QStringLiteral("screen_state")));
    QVERIFY(!wire->contains(QStringLiteral("screened")));
    QVERIFY(!wire->contains(QStringLiteral("screens")));
    for (const QString &key : wire->keys())
        QVERIFY2(!wire->value(key).isArray(),
                 qPrintable(QStringLiteral("wire row carries an array at %1").arg(key)));
}

void TstCaptureIndex::wireFieldRefusesNamesOutsideTheAllowList()
{
    const CaptureRecord row = samplePhoto();

    // An unknown field fails closed: a name the allow-list does not carry is
    // refused outright, never passed through with whatever value it had. The
    // screening trio and the screens[] shape are the names the whole step
    // exists to refuse.
    QVERIFY(!captureWireField(row, QStringLiteral("screen")).has_value());
    QVERIFY(!captureWireField(row, QStringLiteral("screen_state")).has_value());
    QVERIFY(!captureWireField(row, QStringLiteral("screened")).has_value());
    QVERIFY(!captureWireField(row, QStringLiteral("screens")).has_value());
    QVERIFY(!captureWireField(row, QStringLiteral("server_id")).has_value());
    QVERIFY(!captureWireField(row, QStringLiteral("created_by")).has_value());
    QVERIFY(!captureWireField(row, QStringLiteral("made_up_field")).has_value());

    // Known names answer with the row's own value.
    QCOMPARE(captureWireField(row, QStringLiteral("id"))->toString(), row.id);
    QCOMPARE(captureWireField(row, QStringLiteral("caption"))->toString(), row.caption);

    // An unset optional is absent, not refused: the wire simply omits it.
    CaptureRecord bare;
    const std::optional<QJsonValue> absent =
        captureWireField(bare, QStringLiteral("ship_offset_min"));
    QVERIFY(absent.has_value());
    QVERIFY(absent->isUndefined());

    const std::optional<QJsonObject> minimal = captureWireJson(bare);
    QVERIFY(minimal.has_value());
    QVERIFY(!minimal->contains(QStringLiteral("ship_offset_min")));
    QVERIFY(!minimal->contains(QStringLiteral("screen")));
    QVERIFY(!minimal->contains(QStringLiteral("screen_state")));
    QVERIFY(!minimal->contains(QStringLiteral("screened")));
    QVERIFY(!minimal->contains(QStringLiteral("screens")));
}

QTEST_MAIN(TstCaptureIndex)
#include "tst_capture_index.moc"
