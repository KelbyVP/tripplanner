// FileCaptureIndex disk store and FakeCaptureIndex. Temp root only.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QUuid>

#include "CaptureIndex.h"
#include "FakeCaptureIndex.h"
#include "FakePlatformServices.h"

namespace {

const QString kId = QStringLiteral("c0ffee00-0000-4000-8000-000000000001");
const QString kClockId = QStringLiteral("d1000000-0000-4000-8000-000000000001");

QByteArray shaHex(const QByteArray &bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
}

QJsonObject readIndex(const QString &root)
{
    QFile f(QDir(root).filePath(QStringLiteral("index.json")));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(bytes) == bytes.size();
}

CaptureRecord photoRow()
{
    CaptureRecord row;
    row.id = kId;
    row.kind = QStringLiteral("photo");
    row.path = QStringLiteral("2026-09-27/") + kId + QStringLiteral(".jpg");
    row.sha256 = QString::fromLatin1(shaHex(QByteArrayLiteral("jpeg")));
    row.bytes = 4;
    row.mime = QStringLiteral("image/jpeg");
    row.wallAt = QDateTime::fromString(QStringLiteral("2026-09-27T14:03:11-03:00"),
                                       Qt::ISODate);
    row.shipAt = QDateTime::fromString(QStringLiteral("2026-09-27T17:03:11Z"),
                                       Qt::ISODate);
    row.dayDate = QStringLiteral("2026-09-27");
    row.shipOffsetMin = 0;
    row.clockConfidence = 0.4;
    row.offsetSource = QStringLiteral("day_field");
    return row;
}

bool writeMedia(const QString &root, const CaptureRecord &row, const QByteArray &bytes)
{
    const QString abs = QDir(root).filePath(row.path);
    if (!QDir().mkpath(QFileInfo(abs).absolutePath()))
        return false;
    return writeRaw(abs, bytes);
}

void grepSourcesMustStayClean()
{
    const QStringList dirs = {
        QStringLiteral(TP_CLIENT_ROOT "/src/capture"),
        QStringLiteral(TP_CLIENT_ROOT "/src/platform"),
    };
    for (const QString &dirPath : dirs) {
        const QDir dir(dirPath);
        const QStringList files =
            dir.entryList(QStringList{QStringLiteral("*.h"), QStringLiteral("*.cpp")},
                          QDir::Files);
        for (const QString &name : files) {
            QFile f(dir.filePath(name));
            QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(dir.filePath(name)));
            const QByteArray text = f.readAll();
            QVERIFY2(!text.contains("device_local.json"), qPrintable(name));
            QVERIFY2(!text.contains("markRejected"), qPrintable(name));
            QVERIFY2(!text.contains("server_id"), qPrintable(name));
        }
    }
}

} // namespace

class TstCaptureIndex : public QObject
{
    Q_OBJECT

private slots:
    void appendListGetReload();
    void atomicWriteLeavesJsonAndDropsTmp();
    void unmatchedFileRecovery();
    void unmatchedVoiceAndVideoAndUndatedFolder();
    void corruptIndexKeepsMediaAndReports();
    void setCaptionBoundsAndTrim();
    void trashRestoreAndPurge();
    void ingestRemoteWriteMergeSkipKeepCaption();
    void deviceIdFromPlatformAndNoIdentityFile();
    void versionOneStableIdAndClockCount();
    void sourcesForbidIdentityFileServerIdAndReject();
    void scopePersonalBackupLocalOnly();
    void higherVersionRefusesImport();
    void defaultRootIsAppDataCaptures();
    void missingMutatorsFail();
    void fakeAppendListGet();
    void appendFailsWhenRootIsAFile();
    void saveFailRollsBackAndLoadOpenFail();
    void recoverSkipsSidecarsAndMixedJson();
    void ingestRemoteNewDayKeepsOneId();
    void findBySha256HitsAndMisses();
    void listVisibleReturnsAppCaptureAndImported();
    void recoverPngWebpHeicAsPhoto();
};

void TstCaptureIndex::appendListGetReload()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    const CaptureRecord row = photoRow();
    QVERIFY(writeMedia(tmp.path(), row, QByteArrayLiteral("jpeg")));
    QVERIFY(idx.append(row));
    QCOMPARE(idx.listVisible().size(), 1);
    QCOMPARE(idx.get(kId).kind, QStringLiteral("photo"));
    QCOMPARE(idx.get(kId).id, kId);

    FileCaptureIndex reloaded(tmp.path(), plat);
    QCOMPARE(reloaded.listVisible().size(), 1);
    QCOMPARE(reloaded.get(kId).id, kId);
    QCOMPARE(reloaded.get(kId).kind, QStringLiteral("photo"));
    QCOMPARE(reloaded.get(kId).mime, QStringLiteral("image/jpeg"));
    QCOMPARE(reloaded.get(QStringLiteral("missing")).id, QString());
}

void TstCaptureIndex::atomicWriteLeavesJsonAndDropsTmp()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QVERIFY(idx.append(photoRow()));
    QVERIFY(QFile::exists(QDir(tmp.path()).filePath(QStringLiteral("index.json"))));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(QStringLiteral("index.json.tmp"))));
}

void TstCaptureIndex::unmatchedFileRecovery()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString dayDir = QDir(tmp.path()).filePath(QStringLiteral("2026-09-27"));
    QVERIFY(QDir().mkpath(dayDir));
    const QByteArray bytes = QByteArrayLiteral("orphan-jpeg");
    QVERIFY(writeRaw(QDir(dayDir).filePath(QStringLiteral("orphan.jpg")), bytes));

    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QCOMPARE(idx.listVisible().size(), 1);
    const CaptureRecord got = idx.listVisible().at(0);
    QCOMPARE(got.kind, QStringLiteral("photo"));
    QCOMPARE(got.dayDate, QStringLiteral("2026-09-27"));
    QCOMPARE(got.offsetSource, QStringLiteral("unknown"));
    QCOMPARE(got.clockConfidence, 0.0);
    QCOMPARE(got.shipOffsetMin, 0);
    QCOMPARE(got.sha256, QString::fromLatin1(shaHex(bytes)));
    QCOMPARE(got.bytes, bytes.size());
    QCOMPARE(got.source, QStringLiteral("app_capture"));
    QCOMPARE(got.deviceLocalId, plat.id);
}

void TstCaptureIndex::unmatchedVoiceAndVideoAndUndatedFolder()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString misc = QDir(tmp.path()).filePath(QStringLiteral("misc"));
    QVERIFY(QDir().mkpath(misc));
    QVERIFY(writeRaw(QDir(misc).filePath(QStringLiteral("note.m4a")),
                     QByteArrayLiteral("aac")));
    const QString dayDir = QDir(tmp.path()).filePath(QStringLiteral("2026-09-28"));
    QVERIFY(QDir().mkpath(dayDir));
    QVERIFY(writeRaw(QDir(dayDir).filePath(QStringLiteral("clip.mp4")),
                     QByteArrayLiteral("mp4")));
    QVERIFY(writeRaw(QDir(dayDir).filePath(QStringLiteral("clip.poster.jpg")),
                     QByteArrayLiteral("poster")));
    QVERIFY(writeRaw(QDir(dayDir).filePath(QStringLiteral("still.jpeg")),
                     QByteArrayLiteral("jpeg2")));

    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QCOMPARE(idx.listVisible().size(), 3);
    bool sawVoice = false;
    bool sawVideo = false;
    for (const CaptureRecord &row : idx.listVisible()) {
        if (row.kind == QLatin1String("voice")) {
            sawVoice = true;
            QVERIFY(row.dayDate.isEmpty());
            QCOMPARE(row.mime, QStringLiteral("audio/mp4"));
        } else if (row.kind == QLatin1String("video")) {
            sawVideo = true;
            QCOMPARE(row.dayDate, QStringLiteral("2026-09-28"));
            QCOMPARE(row.mime, QStringLiteral("video/mp4"));
        } else if (row.kind == QLatin1String("photo")) {
            QCOMPARE(row.mime, QStringLiteral("image/jpeg"));
        }
    }
    QVERIFY(sawVoice);
    QVERIFY(sawVideo);
}

void TstCaptureIndex::corruptIndexKeepsMediaAndReports()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    CaptureRecord row = photoRow();
    QVERIFY(writeMedia(tmp.path(), row, QByteArrayLiteral("jpeg")));
    QVERIFY(idx.append(row));
    const QString media = QDir(tmp.path()).filePath(row.path);
    QVERIFY(QFile::exists(media));

    const QString indexPath = QDir(tmp.path()).filePath(QStringLiteral("index.json"));
    QVERIFY(writeRaw(indexPath, QByteArrayLiteral("NOTJSON{{{")));

    FileCaptureIndex reloaded(tmp.path(), plat);
    QCOMPARE(reloaded.lastEvent(), QStringLiteral("index_corrupt"));
    QVERIFY(QFile::exists(media));
    QFile leftover(indexPath);
    QVERIFY(leftover.open(QIODevice::ReadOnly));
    QVERIFY(leftover.readAll().contains("NOTJSON"));
    QVERIFY(!reloaded.listVisible().isEmpty());
}

void TstCaptureIndex::setCaptionBoundsAndTrim()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QVERIFY(idx.append(photoRow()));

    const QString ok(500, QLatin1Char('a'));
    QVERIFY(idx.setCaption(kId, ok));
    QCOMPARE(idx.get(kId).caption, ok);

    const QString tooLong(501, QLatin1Char('b'));
    QVERIFY(!idx.setCaption(kId, tooLong));
    QCOMPARE(idx.get(kId).caption, ok);

    QVERIFY(idx.setCaption(kId, QStringLiteral("  hi  ")));
    QCOMPARE(idx.get(kId).caption, QStringLiteral("hi"));
    QVERIFY(idx.setCaption(kId, QStringLiteral("   ")));
    QCOMPARE(idx.get(kId).caption, QString());
}

void TstCaptureIndex::trashRestoreAndPurge()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);

    CaptureRecord keep = photoRow();
    QVERIFY(writeMedia(tmp.path(), keep, QByteArrayLiteral("keep")));
    QVERIFY(idx.append(keep));

    CaptureRecord gone = photoRow();
    gone.id = QStringLiteral("dead0000-0000-4000-8000-000000000002");
    gone.path = QStringLiteral("2026-09-27/") + gone.id + QStringLiteral(".jpg");
    gone.poster = QStringLiteral("2026-09-27/") + gone.id + QStringLiteral(".poster.jpg");
    QVERIFY(writeMedia(tmp.path(), gone, QByteArrayLiteral("gone")));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(gone.poster), QByteArrayLiteral("poster")));
    QVERIFY(idx.append(gone));

    const QDateTime t0 =
        QDateTime::fromString(QStringLiteral("2026-09-27T12:00:00Z"), Qt::ISODate);
    idx.setNow(t0);
    QVERIFY(idx.confirmTrash(keep.id));
    QCOMPARE(idx.get(keep.id).reviewState, QStringLiteral("trash"));
    QCOMPARE(idx.get(keep.id).trashAfter, t0.addDays(7));
    QCOMPARE(idx.listTrash().size(), 1);
    QCOMPARE(idx.listVisible().size(), 1);
    QCOMPARE(idx.purgeExpired(), 0);

    QVERIFY(idx.restore(keep.id));
    QCOMPARE(idx.get(keep.id).reviewState, QStringLiteral("kept"));
    QVERIFY(!idx.get(keep.id).trashAfter.isValid());
    QCOMPARE(idx.listTrash().size(), 0);

    idx.setNow(t0.addDays(-8));
    QVERIFY(idx.confirmTrash(gone.id));
    idx.setNow(t0);
    QCOMPARE(idx.purgeExpired(), 1);
    QVERIFY(idx.get(gone.id).id.isEmpty());
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(gone.path)));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(gone.poster)));
    QCOMPARE(idx.get(keep.id).id, keep.id);
    QVERIFY(QFile::exists(QDir(tmp.path()).filePath(keep.path)));
}

void TstCaptureIndex::ingestRemoteWriteMergeSkipKeepCaption()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);

    CaptureRecord local = photoRow();
    local.remoteId = QStringLiteral("r1");
    local.caption = QStringLiteral("keep-me");
    QVERIFY(writeMedia(tmp.path(), local, QByteArrayLiteral("old")));
    QVERIFY(idx.append(local));

    CaptureRecord incoming = photoRow();
    incoming.id = QStringLiteral("other000-0000-4000-8000-000000000003");
    incoming.remoteId = QStringLiteral("r1");
    incoming.caption = QString();
    incoming.screened = true;
    incoming.screenState = QStringLiteral("screened");
    const QByteArray fresh = QByteArrayLiteral("fresh-bytes");
    QVERIFY(idx.ingestRemote(incoming, fresh));
    const CaptureRecord merged = idx.get(kId);
    QCOMPARE(merged.caption, QStringLiteral("keep-me"));
    QCOMPARE(merged.screened, false);
    QCOMPARE(merged.screenState, QStringLiteral("unscreened"));
    QCOMPARE(merged.sha256, QString::fromLatin1(shaHex(fresh)));
    QVERIFY(QFile::exists(QDir(tmp.path()).filePath(merged.path)));

    QVERIFY(idx.confirmTrash(kId));
    QVERIFY(!idx.ingestRemote(incoming, QByteArrayLiteral("nope")));

    CaptureRecord freshRow = photoRow();
    freshRow.id = QStringLiteral("new00000-0000-4000-8000-000000000004");
    freshRow.remoteId = QStringLiteral("r2");
    freshRow.path.clear();
    QVERIFY(idx.ingestRemote(freshRow, QByteArrayLiteral("brand")));
    const CaptureRecord created = idx.get(freshRow.id);
    QVERIFY(created.path.endsWith(freshRow.id + QStringLiteral(".jpg")));
    QVERIFY(QFile::exists(QDir(tmp.path()).filePath(created.path)));

    CaptureRecord byId = photoRow();
    byId.id = freshRow.id;
    byId.remoteId.clear();
    byId.caption = QStringLiteral("via-id");
    QVERIFY(idx.ingestRemote(byId, QByteArrayLiteral("viaid")));
    QCOMPARE(idx.get(freshRow.id).caption, QStringLiteral("via-id"));

    CaptureRecord noDay = photoRow();
    noDay.id = QStringLiteral("noday000-0000-4000-8000-000000000005");
    noDay.remoteId = QStringLiteral("r3");
    noDay.dayDate.clear();
    noDay.wallAt = QDateTime::fromString(QStringLiteral("2026-10-01T12:00:00Z"),
                                         Qt::ISODate);
    QVERIFY(idx.ingestRemote(noDay, QByteArrayLiteral("noday")));
    QVERIFY(idx.get(noDay.id).path.startsWith(QStringLiteral("2026-10-01/")));

    CaptureRecord nowDay = photoRow();
    nowDay.id = QStringLiteral("now00000-0000-4000-8000-000000000006");
    nowDay.remoteId = QStringLiteral("r4");
    nowDay.dayDate.clear();
    nowDay.wallAt = QDateTime();
    QVERIFY(idx.ingestRemote(nowDay, QByteArrayLiteral("now")));
    QVERIFY(!idx.get(nowDay.id).path.isEmpty());

    CaptureRecord voice = photoRow();
    voice.id = QStringLiteral("voice000-0000-4000-8000-000000000009");
    voice.kind = QStringLiteral("voice");
    voice.remoteId = QStringLiteral("rv");
    voice.mime = QStringLiteral("audio/mp4");
    QVERIFY(idx.ingestRemote(voice, QByteArrayLiteral("aac")));
    QVERIFY(idx.get(voice.id).path.endsWith(QStringLiteral(".m4a")));

    CaptureRecord video = photoRow();
    video.id = QStringLiteral("video000-0000-4000-8000-00000000000a");
    video.kind = QStringLiteral("video");
    video.remoteId = QStringLiteral("rvid");
    video.mime = QStringLiteral("video/mp4");
    QVERIFY(idx.ingestRemote(video, QByteArrayLiteral("mp4")));
    QVERIFY(idx.get(video.id).path.endsWith(QStringLiteral(".mp4")));

    QFile idxFile(QDir(tmp.path()).filePath(QStringLiteral("index.json")));
    QVERIFY(idxFile.open(QIODevice::ReadOnly));
    const QByteArray raw = idxFile.readAll();
    QVERIFY(!raw.contains("server_id"));
}

void TstCaptureIndex::deviceIdFromPlatformAndNoIdentityFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    plat.id = QStringLiteral("injected-device");
    FileCaptureIndex idx(tmp.path(), plat);
    QVERIFY(idx.append(photoRow()));
    QCOMPARE(idx.get(kId).deviceLocalId, QStringLiteral("injected-device"));
    QCOMPARE(readIndex(tmp.path()).value(QStringLiteral("device_local_id")).toString(),
             QStringLiteral("injected-device"));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(QStringLiteral("device_local.json"))));
}

void TstCaptureIndex::versionOneStableIdAndClockCount()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QVERIFY(idx.append(photoRow()));
    ClockObservation obs;
    obs.id = kClockId;
    obs.entryId = kId;
    obs.deviceLocalId = plat.id;
    obs.dayDate = QStringLiteral("2026-09-27");
    obs.detectedOffsetMin = -180;
    obs.confidence = 0.4;
    obs.source = QStringLiteral("day_field");
    obs.observedAt = QDateTime::fromString(QStringLiteral("2026-09-27T14:03:11-03:00"),
                                           Qt::ISODate);
    QVERIFY(idx.appendClock(obs));
    ClockObservation generated;
    generated.entryId = kId;
    QVERIFY(idx.appendClock(generated));
    QVERIFY(!idx.clocks().last().id.isEmpty());
    QCOMPARE(idx.clocks().size(), 2);

    QFile rawFile(QDir(tmp.path()).filePath(QStringLiteral("index.json")));
    QVERIFY(rawFile.open(QIODevice::ReadOnly));
    const QByteArray raw = rawFile.readAll();
    QVERIFY(QRegularExpression(QStringLiteral("^\\s*\\{\\s*\"version\"\\s*:\\s*1"))
                .match(QString::fromUtf8(raw))
                .hasMatch());
    const QJsonObject doc = QJsonDocument::fromJson(raw).object();
    QCOMPARE(doc.value(QStringLiteral("version")).toInt(), 1);
    QCOMPARE(idx.get(kId).id, kId);

    FileCaptureIndex reloaded(tmp.path(), plat);
    QCOMPARE(reloaded.get(kId).id, kId);
    QCOMPARE(reloaded.clocks().size(), 2);
    QCOMPARE(reloaded.clocks().at(0).detectedOffsetMin, -180);
    QCOMPARE(reloaded.clocks().at(0).source, QStringLiteral("day_field"));
}

void TstCaptureIndex::sourcesForbidIdentityFileServerIdAndReject()
{
    grepSourcesMustStayClean();
}

void TstCaptureIndex::scopePersonalBackupLocalOnly()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    CaptureRecord row = photoRow();
    row.scopeKind.clear();
    row.backup.clear();
    row.source.clear();
    row.hasCoords = true;
    row.lat = 44.65;
    row.lon = -63.57;
    QVERIFY(idx.append(row));
    const CaptureRecord got = idx.get(kId);
    QCOMPARE(got.scopeKind, QStringLiteral("personal"));
    QCOMPARE(got.backup, QStringLiteral("local_only"));
    QCOMPARE(got.source, QStringLiteral("app_capture"));
    QCOMPARE(got.reviewState, QStringLiteral("kept"));
    QVERIFY(got.hasCoords);
    QCOMPARE(got.lat, 44.65);

    CaptureRecord anon = photoRow();
    anon.id.clear();
    anon.mime.clear();
    QVERIFY(idx.append(anon));
    QVERIFY(!idx.listVisible().last().id.isEmpty());
    QCOMPARE(idx.listVisible().last().mime, QStringLiteral("image/jpeg"));

    FileCaptureIndex reloaded(tmp.path(), plat);
    QVERIFY(reloaded.get(kId).hasCoords);
    QCOMPARE(reloaded.get(kId).lat, 44.65);
}

void TstCaptureIndex::higherVersionRefusesImport()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QJsonObject doc;
    doc.insert(QStringLiteral("version"), 2);
    QJsonObject entry;
    entry.insert(QStringLiteral("id"), kId);
    entry.insert(QStringLiteral("kind"), QStringLiteral("photo"));
    QJsonArray entries;
    entries.append(entry);
    doc.insert(QStringLiteral("entries"), entries);
    const QByteArray json = QJsonDocument(doc).toJson(QJsonDocument::Indented);
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("index.json")), json));

    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QVERIFY(idx.lastEvent().contains(QStringLiteral("version")));
    QCOMPARE(idx.listVisible().size(), 0);
}

void TstCaptureIndex::defaultRootIsAppDataCaptures()
{
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlanner"));
    QCoreApplication::setApplicationName(QStringLiteral("TripPlanner"));
    const QString path = FileCaptureIndex::defaultRoot();
    const QString norm = QDir::fromNativeSeparators(path);
    QVERIFY(norm.contains(
        QStringLiteral("AppData/Roaming/TripPlanner/TripPlanner/captures")));
    QVERIFY(!norm.contains(QStringLiteral("projects/tripplanner")));
}

void TstCaptureIndex::missingMutatorsFail()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QCOMPARE(idx.get(QString()).id, QString());
    QCOMPARE(idx.purgeExpired(), 0);
    QVERIFY(!idx.setCaption(kId, QStringLiteral("x")));
    QVERIFY(!idx.confirmTrash(kId));
    QVERIFY(!idx.restore(kId));
    QVERIFY(!idx.ingestRemote(photoRow(), QByteArray()));
    QVERIFY(!idx.restore(kId));
    QVERIFY(idx.append(photoRow()));
    QVERIFY(!idx.append(photoRow()));
    QVERIFY(!idx.restore(kId));
}

void TstCaptureIndex::fakeAppendListGet()
{
    FakeCaptureIndex fake;
    CaptureRecord row = photoRow();
    QVERIFY(fake.append(row));
    QCOMPARE(fake.listVisible().size(), 1);
    QCOMPARE(fake.get(kId).kind, QStringLiteral("photo"));
    QVERIFY(fake.setCaption(kId, QStringLiteral("note")));
    QCOMPARE(fake.get(kId).caption, QStringLiteral("note"));
}

void TstCaptureIndex::appendFailsWhenRootIsAFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("blocker"));
    QVERIFY(writeRaw(blocker, QByteArrayLiteral("x")));
    FakePlatformServices plat;
    FileCaptureIndex idx(blocker, plat);
    QVERIFY(!idx.append(photoRow()));
    QVERIFY(!idx.ingestRemote(photoRow(), QByteArrayLiteral("x")));
}

void TstCaptureIndex::saveFailRollsBackAndLoadOpenFail()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    CaptureRecord seeded = photoRow();
    seeded.remoteId = QStringLiteral("r-exist");
    const QByteArray oldBytes = QByteArrayLiteral("jpeg");
    QVERIFY(writeMedia(tmp.path(), seeded, oldBytes));
    QVERIFY(idx.append(seeded));
    ClockObservation obs;
    obs.entryId = kId;
    QVERIFY(idx.appendClock(obs));
    const int clocksBefore = idx.clocks().size();

    const QString tmpDir = QDir(tmp.path()).filePath(QStringLiteral("index.json.tmp"));
    QVERIFY(QDir().mkpath(tmpDir));

    CaptureRecord extra = photoRow();
    extra.id = QStringLiteral("extra000-0000-4000-8000-000000000007");
    QVERIFY(!idx.append(extra));
    QVERIFY(idx.get(extra.id).id.isEmpty());
    QVERIFY(!idx.setCaption(kId, QStringLiteral("nope")));
    QCOMPARE(idx.get(kId).caption, QString());
    QVERIFY(!idx.confirmTrash(kId));
    QCOMPARE(idx.get(kId).reviewState, QStringLiteral("kept"));
    QVERIFY(!idx.appendClock(obs));
    QCOMPARE(idx.clocks().size(), clocksBefore);
    QVERIFY(!idx.ingestRemote(extra, QByteArrayLiteral("x")));
    CaptureRecord mergeFail = photoRow();
    mergeFail.remoteId = QStringLiteral("r-exist");
    mergeFail.caption = QStringLiteral("merged");
    QVERIFY(!idx.ingestRemote(mergeFail, QByteArrayLiteral("merge")));
    QCOMPARE(idx.get(kId).caption, QString());
    QCOMPARE(idx.get(kId).sha256, QString::fromLatin1(shaHex(oldBytes)));
    QFile leftover(QDir(tmp.path()).filePath(seeded.path));
    QVERIFY(leftover.open(QIODevice::ReadOnly));
    QCOMPARE(leftover.readAll(), oldBytes);
    leftover.close();
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(seeded.path + QStringLiteral(".tmp"))));

    QVERIFY(QDir(tmpDir).rmdir(tmpDir));
    QVERIFY(idx.confirmTrash(kId));
    QVERIFY(QDir().mkpath(tmpDir));
    QVERIFY(!idx.restore(kId));
    QCOMPARE(idx.get(kId).reviewState, QStringLiteral("trash"));
    idx.setNow(QDateTime::fromString(QStringLiteral("2030-01-01T00:00:00Z"), Qt::ISODate));
    QCOMPARE(idx.purgeExpired(), 0);
    QCOMPARE(idx.get(kId).id, kId);
    QVERIFY(QDir(tmpDir).rmdir(tmpDir));

    const QString dest = QDir(tmp.path()).filePath(QStringLiteral("index.json"));
    QVERIFY(QFile::remove(dest));
    QVERIFY(QDir().mkpath(dest));
    QVERIFY(writeRaw(QDir(dest).filePath(QStringLiteral("blocker.txt")),
                     QByteArrayLiteral("x")));
    QVERIFY(!idx.setCaption(kId, QStringLiteral("blocked")));

    QTemporaryDir loadTmp;
    QVERIFY(loadTmp.isValid());
    QVERIFY(QDir().mkpath(QDir(loadTmp.path()).filePath(QStringLiteral("index.json"))));
    FileCaptureIndex unreadable(loadTmp.path(), plat);
    QCOMPARE(unreadable.lastEvent(), QStringLiteral("index_corrupt"));

    QTemporaryDir mediaTmp;
    QVERIFY(mediaTmp.isValid());
    FileCaptureIndex writer(mediaTmp.path(), plat);
    CaptureRecord dirFile = photoRow();
    dirFile.id = QStringLiteral("dirf0000-0000-4000-8000-000000000008");
    const QString mediaDir = QDir(mediaTmp.path()).filePath(
        QStringLiteral("2026-09-27/") + dirFile.id + QStringLiteral(".jpg"));
    QVERIFY(QDir().mkpath(mediaDir));
    QVERIFY(!writer.ingestRemote(dirFile, QByteArrayLiteral("bytes")));

    QTemporaryDir tmpAsDir;
    QVERIFY(tmpAsDir.isValid());
    FileCaptureIndex blockedTmp(tmpAsDir.path(), plat);
    CaptureRecord tmpBlock = photoRow();
    tmpBlock.id = QStringLiteral("tmpb0000-0000-4000-8000-00000000000b");
    const QString mediaTmpPath = QDir(tmpAsDir.path()).filePath(
        QStringLiteral("2026-09-27/") + tmpBlock.id + QStringLiteral(".jpg.tmp"));
    QVERIFY(QDir().mkpath(mediaTmpPath));
    QVERIFY(!blockedTmp.ingestRemote(tmpBlock, QByteArrayLiteral("bytes")));
}

void TstCaptureIndex::recoverSkipsSidecarsAndMixedJson()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("note.txt")),
                     QByteArrayLiteral("txt")));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("index.json.tmp")),
                     QByteArrayLiteral("tmp")));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("stray.tmp")),
                     QByteArrayLiteral("tmp2")));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("scan_state.json")),
                     QByteArrayLiteral("{}")));

    QJsonObject doc;
    doc.insert(QStringLiteral("version"), 1);
    QJsonArray entries;
    entries.append(QStringLiteral("skip"));
    QJsonObject good;
    good.insert(QStringLiteral("id"), kId);
    good.insert(QStringLiteral("kind"), QStringLiteral("photo"));
    good.insert(QStringLiteral("source"), QString());
    good.insert(QStringLiteral("screen_state"), QString());
    good.insert(QStringLiteral("review_state"), QString());
    entries.append(good);
    doc.insert(QStringLiteral("entries"), entries);
    QJsonArray clocks;
    clocks.append(1);
    QJsonObject clock;
    clock.insert(QStringLiteral("id"), kClockId);
    clocks.append(clock);
    doc.insert(QStringLiteral("clocks"), clocks);
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("index.json")),
                     QJsonDocument(doc).toJson()));

    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QCOMPARE(idx.listVisible().size(), 1);
    QCOMPARE(idx.get(kId).source, QStringLiteral("app_capture"));
    QCOMPARE(idx.get(kId).screenState, QStringLiteral("unscreened"));
    QCOMPARE(idx.get(kId).reviewState, QStringLiteral("kept"));
    QCOMPARE(idx.clocks().size(), 1);
}

void TstCaptureIndex::ingestRemoteNewDayKeepsOneId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);

    CaptureRecord local = photoRow();
    local.remoteId = QStringLiteral("r-day");
    local.poster = QStringLiteral("2026-09-27/") + kId + QStringLiteral(".poster.jpg");
    QVERIFY(writeMedia(tmp.path(), local, QByteArrayLiteral("old")));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(local.poster), QByteArrayLiteral("poster")));
    QVERIFY(idx.append(local));
    const QString oldAbs = QDir(tmp.path()).filePath(local.path);
    const QString oldPoster = QDir(tmp.path()).filePath(local.poster);

    CaptureRecord incoming = photoRow();
    incoming.remoteId = QStringLiteral("r-day");
    incoming.dayDate = QStringLiteral("2026-10-02");
    incoming.poster.clear();
    const QByteArray next = QByteArrayLiteral("new-day");
    QVERIFY(idx.ingestRemote(incoming, next));
    const CaptureRecord got = idx.get(kId);
    QCOMPARE(got.path, QStringLiteral("2026-10-02/") + kId + QStringLiteral(".jpg"));
    QCOMPARE(idx.listVisible().size(), 1);
    QVERIFY(!QFile::exists(oldAbs));
    QVERIFY(!QFile::exists(oldPoster));
    QVERIFY(QFile::exists(QDir(tmp.path()).filePath(got.path)));

    FileCaptureIndex reloaded(tmp.path(), plat);
    QCOMPARE(reloaded.listVisible().size(), 1);
    QCOMPARE(reloaded.get(kId).id, kId);
    QCOMPARE(reloaded.get(kId).path, got.path);
    QCOMPARE(reloaded.get(kId).sha256, QString::fromLatin1(shaHex(next)));

    int media = 0;
    QDirIterator it(tmp.path(), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo info(it.next());
        const QString suffix = info.suffix().toLower();
        if (suffix == QLatin1String("jpg") || suffix == QLatin1String("m4a")
            || suffix == QLatin1String("mp4")) {
            ++media;
        }
    }
    QCOMPARE(media, 1);

    const QString cloneDir = QDir(tmp.path()).filePath(QStringLiteral("2026-10-03"));
    QVERIFY(QDir().mkpath(cloneDir));
    QVERIFY(writeRaw(QDir(cloneDir).filePath(kId + QStringLiteral(".jpg")),
                     QByteArrayLiteral("clone")));
    FileCaptureIndex again(tmp.path(), plat);
    QCOMPARE(again.listVisible().size(), 1);
    QCOMPARE(again.get(kId).path, got.path);
}

void TstCaptureIndex::findBySha256HitsAndMisses()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    CaptureRecord row = photoRow();
    QVERIFY(idx.append(row));
    QCOMPARE(idx.findBySha256(row.sha256).id, kId);
    QCOMPARE(idx.findBySha256(row.sha256.toUpper()).id, kId);
    QCOMPARE(idx.findBySha256(QStringLiteral("deadbeef")).id, QString());
    QCOMPARE(idx.findBySha256(QString()).id, QString());

    FakeCaptureIndex fake;
    QVERIFY(fake.append(row));
    QCOMPARE(fake.findBySha256(row.sha256).id, kId);
    QCOMPARE(fake.findBySha256(QStringLiteral("nope")).id, QString());
}

void TstCaptureIndex::listVisibleReturnsAppCaptureAndImported()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    CaptureRecord app = photoRow();
    app.source = QStringLiteral("app_capture");
    QVERIFY(idx.append(app));
    CaptureRecord imported = photoRow();
    imported.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000099");
    imported.source = QStringLiteral("imported");
    imported.importRoute = QStringLiteral("picker");
    imported.importFilename = QStringLiteral("roll.jpg");
    imported.sha256 = QString::fromLatin1(shaHex(QByteArrayLiteral("other")));
    QVERIFY(idx.append(imported));
    const QVector<CaptureRecord> vis = idx.listVisible();
    QCOMPARE(vis.size(), 2);
    QCOMPARE(vis.at(0).source, QStringLiteral("app_capture"));
    QCOMPARE(vis.at(1).source, QStringLiteral("imported"));
    QCOMPARE(idx.findBySha256(imported.sha256).importFilename,
             QStringLiteral("roll.jpg"));
}

void TstCaptureIndex::recoverPngWebpHeicAsPhoto()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString dayDir = QDir(tmp.path()).filePath(QStringLiteral("2026-09-27"));
    QVERIFY(QDir().mkpath(dayDir));
    QVERIFY(writeRaw(QDir(dayDir).filePath(QStringLiteral("a.png")),
                     QByteArrayLiteral("png")));
    QVERIFY(writeRaw(QDir(dayDir).filePath(QStringLiteral("b.webp")),
                     QByteArrayLiteral("webp")));
    QVERIFY(writeRaw(QDir(dayDir).filePath(QStringLiteral("c.heic")),
                     QByteArrayLiteral("heic")));

    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    QCOMPARE(idx.listVisible().size(), 3);
    for (const CaptureRecord &row : idx.listVisible())
        QCOMPARE(row.kind, QStringLiteral("photo"));
}

QTEST_MAIN(TstCaptureIndex)
#include "tst_capture_index.moc"
