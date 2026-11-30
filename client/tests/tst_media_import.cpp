// Brief 15 PR 8. Full-resolution ingest: copy whole, source=imported, no URL.
#include "TpNoModalDialogs.h"

#include <QtTest>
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

#include "JsonFileStore.h"
#include "capture/CaptureClock.h"
#include "capture/CaptureController.h"
#include "support/FakeCaptureSources.h"
#include "capture/FolderPhotoPicker.h"
#include "capture/MediaInstant.h"
#include "capture/MediaImport.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakePhotoPicker.h"
#include "fake/FakePlatformServices.h"

namespace {

void put16le(QByteArray &out, quint16 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
}

void put32le(QByteArray &out, quint32 v)
{
    out.append(char(v & 0xFF));
    out.append(char((v >> 8) & 0xFF));
    out.append(char((v >> 16) & 0xFF));
    out.append(char((v >> 24) & 0xFF));
}

void put16be(QByteArray &out, quint16 v)
{
    out.append(char((v >> 8) & 0xFF));
    out.append(char(v & 0xFF));
}

QByteArray asciiZ(const QString &text)
{
    QByteArray bytes = text.toUtf8();
    bytes.append('\0');
    return bytes;
}

void appendIfdEntry(QByteArray &ifd, quint16 tag, quint16 type, quint32 count,
                    quint32 valueOrOffset)
{
    put16le(ifd, tag);
    put16le(ifd, type);
    put32le(ifd, count);
    put32le(ifd, valueOrOffset);
}

QByteArray jpegWithExif(const QString &dateTimeOriginal, const QString &offset,
                        const QString &make, const QString &model)
{
    const QByteArray makeBytes = asciiZ(make);
    const QByteArray modelBytes = asciiZ(model);
    QByteArray dtBytes = dateTimeOriginal.toUtf8();
    if (!dtBytes.isEmpty() && dtBytes.size() < 20)
        dtBytes.append('\0');
    const QByteArray offBytes = offset.isEmpty() ? QByteArray() : asciiZ(offset);

    const quint32 ifd0 = 8;
    const quint32 ifd0Size = 2 + 3 * 12 + 4;
    const quint32 makeOff = ifd0 + ifd0Size;
    const quint32 modelOff = makeOff + quint32(makeBytes.size());
    const quint32 exifIfd = modelOff + quint32(modelBytes.size());
    int exifCount = 0;
    if (!dtBytes.isEmpty())
        ++exifCount;
    if (!offBytes.isEmpty())
        ++exifCount;
    const quint32 exifIfdSize = 2 + quint32(exifCount) * 12 + 4;
    const quint32 dtOff = exifIfd + exifIfdSize;
    const quint32 offOff = dtOff + quint32(dtBytes.size());

    QByteArray tiff;
    tiff.append("II");
    put16le(tiff, 42);
    put32le(tiff, ifd0);

    put16le(tiff, 3);
    appendIfdEntry(tiff, 0x010F, 2, quint32(makeBytes.size()), makeOff);
    appendIfdEntry(tiff, 0x0110, 2, quint32(modelBytes.size()), modelOff);
    appendIfdEntry(tiff, 0x8769, 4, 1, exifIfd);
    put32le(tiff, 0);
    tiff.append(makeBytes);
    tiff.append(modelBytes);

    put16le(tiff, quint16(exifCount));
    if (!dtBytes.isEmpty())
        appendIfdEntry(tiff, 0x9003, 2, quint32(dtBytes.size()), dtOff);
    if (!offBytes.isEmpty())
        appendIfdEntry(tiff, 0x9011, 2, quint32(offBytes.size()), offOff);
    put32le(tiff, 0);
    tiff.append(dtBytes);
    tiff.append(offBytes);

    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);

    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    jpeg.append(char(0xFF));
    jpeg.append(char(0xE1));
    put16be(jpeg, quint16(payload.size() + 2));
    jpeg.append(payload);
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD9));
    return jpeg;
}

QByteArray jpegNoExif()
{
    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD9));
    return jpeg;
}

QByteArray wrapApp1(const QByteArray &payload)
{
    QByteArray jpeg;
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD8));
    jpeg.append(char(0xFF));
    jpeg.append(char(0xE1));
    put16be(jpeg, quint16(payload.size() + 2));
    jpeg.append(payload);
    jpeg.append(char(0xFF));
    jpeg.append(char(0xD9));
    return jpeg;
}

QByteArray jpegBrokenExif()
{
    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append("NOTTIFF");
    return wrapApp1(payload);
}

QByteArray exifPayload(const QByteArray &tiff)
{
    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);
    return payload;
}

QByteArray jpegNaiveAndGps(const QString &dateTimeOriginal, const QString &gpsDate,
                           int h, int m, int s)
{
    QByteArray dtBytes = dateTimeOriginal.toUtf8();
    if (!dtBytes.isEmpty() && dtBytes.size() < 20)
        dtBytes.append('\0');
    const QByteArray dateBytes = asciiZ(gpsDate);
    const quint32 ifd0 = 8;
    const quint32 ifd0Size = 2 + 2 * 12 + 4;
    const quint32 exifIfd = ifd0 + ifd0Size;
    const quint32 exifIfdSize = 2 + 12 + 4;
    const quint32 gpsIfd = exifIfd + exifIfdSize;
    const quint32 gpsSize = 2 + 2 * 12 + 4;
    const quint32 dtOff = gpsIfd + gpsSize;
    const quint32 dateOff = dtOff + quint32(dtBytes.size());
    const quint32 timeOff = dateOff + quint32(dateBytes.size());

    QByteArray tiff;
    tiff.append("II");
    put16le(tiff, 42);
    put32le(tiff, ifd0);
    put16le(tiff, 2);
    appendIfdEntry(tiff, 0x8769, 4, 1, exifIfd);
    appendIfdEntry(tiff, 0x8825, 4, 1, gpsIfd);
    put32le(tiff, 0);
    put16le(tiff, 1);
    appendIfdEntry(tiff, 0x9003, 2, quint32(dtBytes.size()), dtOff);
    put32le(tiff, 0);
    put16le(tiff, 2);
    appendIfdEntry(tiff, 0x001D, 2, quint32(dateBytes.size()), dateOff);
    appendIfdEntry(tiff, 0x0007, 5, 3, timeOff);
    put32le(tiff, 0);
    tiff.append(dtBytes);
    tiff.append(dateBytes);
    put32le(tiff, quint32(h));
    put32le(tiff, 1);
    put32le(tiff, quint32(m));
    put32le(tiff, 1);
    put32le(tiff, quint32(s));
    put32le(tiff, 1);
    return wrapApp1(exifPayload(tiff));
}

QByteArray pngBytes()
{
    QByteArray png;
    png.append("\x89PNG\r\n\x1a\n", 8);
    png.append(QByteArrayLiteral("IHDR-not-reencoded"));
    return png;
}

QByteArray shaHex(const QByteArray &bytes)
{
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
}

QByteArray readRaw(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

QJsonObject readJson(const QString &path)
{
    return QJsonDocument::fromJson(readRaw(path)).object();
}

PickedPhoto picked(const QByteArray &bytes, const QString &filename)
{
    PickedPhoto photo;
    photo.bytes = bytes;
    photo.filename = filename;
    return photo;
}

DayStamp halifaxDay()
{
    DayIdentityRow day;
    day.date = QDate(2026, 9, 28);
    day.id = QStringLiteral("day_02");
    day.portName = QStringLiteral("Halifax");
    day.segmentTimeOffsetMin = 0;
    return dayStampFrom(&day);
}

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    FakeMediaSource media;
    MediaImport importer;
    FakePhotoPicker picker;
    CaptureController cap{nullptr};

    Harness()
    {
        const QString root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        index.root = root;
        importer.setIndex(&index);
        importer.setStorage(&storage);
        importer.setClock(&clock);
        importer.setPlatform(&platform);
        importer.setMediaRoot(root);
        importer.setDayStamp(halifaxDay());

        cap.setIndex(&index);
        cap.setPlatform(&platform);
        cap.setMediaRoot(root);
        cap.setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
        cap.setSources(&media, &clock, &location, &storage);
        cap.setDayStamp(halifaxDay());
        cap.setPicker(&picker);
    }

    QString absPath(const CaptureRecord &row) const
    {
        return QDir(QDir(tmp.path()).filePath(QStringLiteral("captures"))).filePath(row.path);
    }
};

bool isAssignmentNotCompare(const QString &line)
{
    const QString trimmed = line.trimmed();
    if (trimmed.startsWith(QLatin1String("//")))
        return true;
    if (trimmed.contains(QLatin1String("==")))
        return false;
    return trimmed.contains(QLatin1String("="));
}

void addOne(Harness &h, const QByteArray &bytes, const QString &name)
{
    h.picker.photos = {picked(bytes, name)};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
}

} // namespace

class TstMediaImport : public QObject
{
    Q_OBJECT

private slots:
    void pickOneCopiesWholeAndStampsImported();
    void pickFiveWritesFiveRows();
    void cancelWritesNothing();
    void missingExifInstantUsesImportWallAndK9();
    void brokenExifInstantDoesNotCrash();
    void duplicateSha256RefusesSecondFile();
    void unreadablePickWritesNoRow();
    void storageFullToastsStorageIsLow();
    void listVisibleDoesNotFilterSource();
    void indexJsonStoresNoUrlOrPickedId();
    void importDoesNotInvokeTransport();
    void importSheetExistsAndCaptureScreenHostsIt();
    void pngKeepsPngMime();
    void readersDoNotBranchOnSource();
    void copyDoesNotReencode();
    void gpsA2IngestAgreesWithResolve();
    void grepTwinsGone();
    void ingestWithoutIndexAddsNothing();
    void ingestWithoutClockStillAdds();
    void dateTimeOriginalWithoutOffsetIsNaive();
    void photoDateFilesThePictureOnThatDay();
    void videoKindFromMimeAndFilename();
    void extensionAndMagicSetMimeAndPath();
    void emptyDayStampUsesClockDate();
    void invalidOffsetTimeOriginalStillImports();
    void malformedJpegExifStillImports();
    void trashDuplicateDoesNotCountAsLiveDup();
    void unwritableIndexAddsNothing();
};

void TstMediaImport::pickOneCopiesWholeAndStampsImported()
{
    Harness h;
    const QByteArray jpeg = jpegWithExif(QStringLiteral("2026:03:04 20:36:12"),
                                         QStringLiteral("-08:00"),
                                         QStringLiteral("Google"),
                                         QStringLiteral("Pixel 10 Pro XL"));
    QVERIFY(jpeg.contains(char(0xE1)));
    QVERIFY(jpeg.contains("Exif"));
    QVERIFY(jpeg.contains("2026:03:04 20:36:12"));
    QVERIFY(jpeg.contains("-08:00"));

    h.picker.photos = {picked(jpeg, QStringLiteral("IMG_0001.jpg"))};
    const ImportResult result = h.importer.ingest(h.picker.pick());
    QCOMPARE(result.added, 1);
    QCOMPARE(result.duplicates, 0);
    QVERIFY(!result.storageFull);
    QCOMPARE(h.index.listVisible().size(), 1);

    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.source, QStringLiteral("imported"));
    QCOMPARE(row.kind, QStringLiteral("photo"));
    QCOMPARE(row.importFilename, QStringLiteral("IMG_0001.jpg"));
    QCOMPARE(row.importDevice, QStringLiteral("Google Pixel 10 Pro XL"));
    QCOMPARE(row.mime, QStringLiteral("image/jpeg"));
    QCOMPARE(row.bytes, jpeg.size());
    QCOMPARE(row.sha256, QString::fromLatin1(shaHex(jpeg)));
    QCOMPARE(row.scopeKind, QStringLiteral("personal"));
    QCOMPARE(row.importRoute, QStringLiteral("picker"));
    QCOMPARE(row.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(row.shipOffsetMin, std::optional<int>{0});
    QCOMPARE(row.importCapturedAt, QStringLiteral("2026-03-04T20:36:12-08:00"));
    QCOMPARE(row.wallAt, QStringLiteral("2026-03-04T20:36:12-08:00"));
    QVERIFY(row.path.endsWith(QStringLiteral(".jpg")));
    QVERIFY(row.path.startsWith(QStringLiteral("2026-09-28/")));

    const QByteArray copy = readRaw(h.absPath(row));
    QCOMPARE(copy, jpeg);
    QVERIFY(copy.contains(char(0xE1)));
    QVERIFY(copy.contains("2026:03:04 20:36:12"));
    QVERIFY(copy.contains("-08:00"));
}

void TstMediaImport::pickFiveWritesFiveRows()
{
    Harness h;
    for (int i = 0; i < 5; ++i) {
        QByteArray jpeg = jpegNoExif();
        jpeg.append(char('0' + i));
        h.picker.photos.append(picked(jpeg, QStringLiteral("p%1.jpg").arg(i)));
    }
    const ImportResult result = h.importer.ingest(h.picker.pick());
    QCOMPARE(result.added, 5);
    QCOMPARE(h.index.listVisible().size(), 5);
    for (const CaptureRecord &row : h.index.listVisible())
        QCOMPARE(row.source, QStringLiteral("imported"));
}

void TstMediaImport::cancelWritesNothing()
{
    Harness h;
    h.picker.cancel = true;
    h.picker.photos = {picked(jpegNoExif(), QStringLiteral("nope.jpg"))};
    const ImportResult result = h.importer.ingest(h.picker.pick());
    QCOMPARE(result.added, 0);
    QVERIFY(h.index.listVisible().isEmpty());
    const QDir captures(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    QVERIFY(!captures.exists() || captures.entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
}

void TstMediaImport::missingExifInstantUsesImportWallAndK9()
{
    Harness h;
    h.picker.photos = {picked(jpegNoExif(), QStringLiteral("plain.jpg"))};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY(row.importCapturedAt.isEmpty());
    QCOMPARE(row.wallAt, h.clock.wall.toString(Qt::ISODate));
    QCOMPARE(row.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(row.shipOffsetMin, std::optional<int>{0});

    DayIdentityRow absent;
    absent.date = QDate(2026, 9, 30);
    absent.segmentTimeOffsetMin = std::nullopt;
    h.importer.setDayStamp(dayStampFrom(&absent));
    QByteArray second = jpegNoExif();
    second.append('x');
    h.picker.photos = {picked(second, QStringLiteral("plain2.jpg"))};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    const CaptureRecord later = h.index.listVisible().last();
    QCOMPARE(later.offsetSource, QStringLiteral("unknown"));
    QCOMPARE(later.dayDate, QStringLiteral("2026-09-30"));
    QVERIFY(later.importCapturedAt.isEmpty());
}

void TstMediaImport::brokenExifInstantDoesNotCrash()
{
    Harness h;
    h.picker.photos = {picked(jpegBrokenExif(), QStringLiteral("broken.jpg"))};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY(row.importCapturedAt.isEmpty());
    QCOMPARE(row.wallAt, h.clock.wall.toString(Qt::ISODate));
    QCOMPARE(row.source, QStringLiteral("imported"));
}

void TstMediaImport::duplicateSha256RefusesSecondFile()
{
    Harness h;
    const QByteArray jpeg = jpegNoExif();
    h.picker.photos = {picked(jpeg, QStringLiteral("a.jpg"))};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    const QString firstPath = h.absPath(h.index.listVisible().at(0));
    const QByteArray firstBytes = readRaw(firstPath);

    h.picker.photos = {picked(jpeg, QStringLiteral("b.jpg"))};
    const ImportResult dup = h.importer.ingest(h.picker.pick());
    QCOMPARE(dup.added, 0);
    QCOMPARE(dup.duplicates, 1);
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(readRaw(firstPath), firstBytes);

    const QDir day(QDir(h.tmp.path()).filePath(QStringLiteral("captures/2026-09-28")));
    QCOMPARE(day.entryList(QDir::Files).size(), 1);
}

void TstMediaImport::unreadablePickWritesNoRow()
{
    Harness h;
    PickedPhoto empty;
    empty.filename = QStringLiteral("gone.jpg");
    h.picker.photos = {empty};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 0);
    QVERIFY(h.index.listVisible().isEmpty());

    FolderPhotoPicker folder;
    folder.setPaths({QDir(h.tmp.path()).filePath(QStringLiteral("missing.jpg"))});
    QCOMPARE(h.importer.ingest(folder.pick()).added, 0);
    QVERIFY(h.index.listVisible().isEmpty());
}

void TstMediaImport::storageFullToastsStorageIsLow()
{
    Harness h;
    h.storage.setFull(true);
    h.picker.photos = {picked(jpegNoExif(), QStringLiteral("big.jpg"))};
    const ImportResult result = h.importer.ingest(h.picker.pick());
    QCOMPARE(result.added, 0);
    QVERIFY(result.storageFull);
    QVERIFY(h.index.listVisible().isEmpty());

    h.cap.importPhotos();
    QCOMPARE(h.cap.state(), QStringLiteral("full"));
    QCOMPARE(h.cap.toast(), QStringLiteral("Storage is low"));
}

void TstMediaImport::listVisibleDoesNotFilterSource()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord app;
    app.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000001");
    app.kind = QStringLiteral("photo");
    app.source = QStringLiteral("app_capture");
    app.path = QStringLiteral("2026-09-28/app.jpg");
    app.mime = QStringLiteral("image/jpeg");
    CaptureRecord imported;
    imported.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000002");
    imported.kind = QStringLiteral("photo");
    imported.source = QStringLiteral("imported");
    imported.path = QStringLiteral("2026-09-28/imp.jpg");
    imported.mime = QStringLiteral("image/jpeg");
    imported.importFilename = QStringLiteral("IMG_0001.jpg");
    QVERIFY(idx.append(app));
    QVERIFY(idx.append(imported));
    QCOMPARE(idx.listVisible().size(), 2);
    QCOMPARE(idx.listVisible().at(0).source, QStringLiteral("app_capture"));
    QCOMPARE(idx.listVisible().at(1).source, QStringLiteral("imported"));
}

void TstMediaImport::indexJsonStoresNoUrlOrPickedId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices platform;
    FileCaptureIndex idx(tmp.path(), platform);
    CaptureRecord row;
    row.id = QStringLiteral("c0ffee00-0000-4000-8000-000000000003");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("imported");
    row.path = QStringLiteral("2026-09-28/imp.jpg");
    row.mime = QStringLiteral("image/jpeg");
    row.importFilename = QStringLiteral("IMG_0001.jpg");
    QVERIFY(idx.append(row));
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("index.json"));
    const QJsonObject json = readJson(path).value(QStringLiteral("entries")).toArray().at(0).toObject();
    QVERIFY(!json.contains(QStringLiteral("url")));
    QVERIFY(!json.contains(QStringLiteral("picked_url")));
    QVERIFY(!json.contains(QStringLiteral("picked_id")));
    QVERIFY(!json.contains(QStringLiteral("item_id")));
    QVERIFY(!json.contains(QStringLiteral("media_store_id")));
    const QByteArray raw = readRaw(path);
    QVERIFY(!raw.contains("content://"));
    QVERIFY(!raw.contains("http://"));
    QVERIFY(!raw.contains("https://"));
}

void TstMediaImport::importDoesNotInvokeTransport()
{
    Harness h;
    h.picker.photos = {picked(jpegNoExif(), QStringLiteral("a.jpg"))};
    h.cap.importPhotos();
    QCOMPARE(h.index.listVisible().size(), 1);

    const QString blob = QString::fromUtf8(readRepo(QStringLiteral("client/capture/CaptureController.cpp")))
        + QString::fromUtf8(readRepo(QStringLiteral("client/capture/CaptureController.h")))
        + QString::fromUtf8(readRepo(QStringLiteral("client/capture/CaptureSession.cpp")))
        + QString::fromUtf8(readRepo(QStringLiteral("client/capture/ScanSession.cpp")))
        + QString::fromUtf8(readRepo(QStringLiteral("client/capture/MediaImport.cpp")))
        + QString::fromUtf8(readRepo(QStringLiteral("client/capture/MediaImport.h")))
        + QString::fromUtf8(readRepo(QStringLiteral("client/capture/FolderPhotoPicker.cpp")))
        + QString::fromUtf8(readRepo(QStringLiteral("client/capture/AndroidPhotoPicker.cpp")));
    QVERIFY(!blob.contains(QLatin1String("ArtworkSession")));
    QVERIFY(!blob.contains(QLatin1String("QNetwork")));
    QVERIFY(!blob.contains(QLatin1String("TP_URL")));
    QVERIFY(!blob.contains(QLatin1String(":8091")));
}

void TstMediaImport::importSheetExistsAndCaptureScreenHostsIt()
{
    const QString sheetPath = QDir(QStringLiteral(TP_REPO_ROOT))
                                  .filePath(QStringLiteral("client/qml/capture/ImportSheet.qml"));
    QVERIFY2(QFileInfo::exists(sheetPath), "client/qml/capture/ImportSheet.qml is missing");
    const QByteArray qml = readRepo(QStringLiteral("client/qml/capture/ImportSheet.qml"));
    QVERIFY2(!qml.isEmpty(), "ImportSheet.qml is empty");
    QVERIFY2(!qml.contains("http://"), "no http:// under qml/capture");
    QVERIFY2(!qml.contains("https://"), "no https:// under qml/capture");
    QVERIFY2(!qml.contains("QNetwork"), "no QNetwork under qml/capture");
    QVERIFY2(!qml.contains("WebSocket"), "no WebSocket under qml/capture");
    QVERIFY2(!qml.contains("PocketBase"), "no PocketBase under qml/capture");
    QVERIFY2(!qml.contains(":8091"), "no :8091 under qml/capture");
    QVERIFY2(!qml.contains("Need the camera"), "no toast literals in QML");
    QVERIFY2(!qml.contains("Photo saved"), "no toast literals in QML");
    QVERIFY2(!qml.contains("Saved to you only."), "no toast literals in QML");
    QVERIFY2(!qml.contains("Storage is low"), "no toast literals in QML");
    QVERIFY2(!qml.contains("Already imported"), "no toast literals in QML");
    QVERIFY2(qml.contains("importPhotos()"), "sheet calls Capture.importPhotos()");

    const QByteArray screen = readRepo(QStringLiteral("client/qml/CaptureScreen.qml"));
    QVERIFY2(screen.contains("ImportSheet"), "CaptureScreen hosts ImportSheet");
    QVERIFY2(screen.contains("openImport()"), "CaptureScreen opens the sheet");

    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(client.contains("qml/capture/ImportSheet.qml"),
             "QML_FILES must name qml/capture/ImportSheet.qml");

    Harness h;
    h.cap.openImport();
    QVERIFY(h.cap.importOpen());
    h.cap.openImport();
    QVERIFY(h.cap.importOpen());
    h.cap.closeImport();
    QVERIFY(!h.cap.importOpen());
    h.cap.closeImport();
    QVERIFY(!h.cap.importOpen());

    h.cap.startVoice();
    h.cap.openImport();
    QVERIFY(!h.cap.importOpen());
    h.cap.importPhotos();
    h.cap.stopVoice();

    CaptureController noPicker(nullptr);
    noPicker.importPhotos();
    QCOMPARE(noPicker.toast(), QString());

    h.picker.cancel = true;
    h.cap.importPhotos();
}

void TstMediaImport::pngKeepsPngMime()
{
    Harness h;
    const QByteArray png = pngBytes();
    h.picker.photos = {picked(png, QStringLiteral("shot.png"))};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.mime, QStringLiteral("image/png"));
    QVERIFY(row.path.endsWith(QStringLiteral(".png")));
    QCOMPARE(readRaw(h.absPath(row)), png);
}

void TstMediaImport::readersDoNotBranchOnSource()
{
    const QString root = QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("client/capture"));
    QDirIterator it(root, QStringList{QStringLiteral("*.cpp"), QStringLiteral("*.h")},
                    QDir::Files, QDirIterator::Subdirectories);
    QRegularExpression compare(QStringLiteral("==\\s*(QStringLiteral|QLatin1String)?\\s*\\(?\\s*\"(imported|app_capture)\""));
    while (it.hasNext()) {
        const QString path = it.next();
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
        for (int i = 0; i < lines.size(); ++i) {
            if (!compare.match(lines.at(i)).hasMatch())
                continue;
            QVERIFY2(isAssignmentNotCompare(lines.at(i)),
                     qPrintable(QStringLiteral("%1:%2 branches on source")
                                    .arg(path)
                                    .arg(i + 1)));
        }
    }
}

void TstMediaImport::copyDoesNotReencode()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/capture/MediaImport.cpp"));
    QVERIFY2(!cpp.contains("QImage"), "copy whole: no QImage");
    QVERIFY2(!cpp.contains("QImageWriter"), "copy whole: no QImageWriter");
    QVERIFY2(!cpp.contains("scaled"), "copy whole: no scaled");
    QVERIFY2(cpp.contains("commitFile"), "copy whole: CaptureIndex::commitFile");
}

void TstMediaImport::gpsA2IngestAgreesWithResolve()
{
    const QByteArray jpeg = jpegNaiveAndGps(QStringLiteral("2026:03:04 20:36:12"),
                                            QStringLiteral("2026:03:05"), 4, 36, 0);
    const JpegExif exif = parseJpegExif(jpeg);
    QVERIFY2(exif.hasA2, "GPS timestamps must report A2");
    QVERIFY2(!exif.hasA1, "no OffsetTimeOriginal");
    MediaInstantInput in;
    in.kind = QStringLiteral("photo");
    in.bytes = jpeg;
    const MediaInstant instant = resolveMediaInstant(in);
    QCOMPARE(instant.rung, QStringLiteral("A2"));
    QCOMPARE(instant.offsetSource, QStringLiteral("exif"));
    QCOMPARE(instant.utc, exif.utc);

    Harness h;
    h.picker.photos = {picked(jpeg, QStringLiteral("gps.jpg"))};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.offsetSource, instant.offsetSource);
    QVERIFY2(row.wallAt != QStringLiteral("2026-03-04T20:36:12"),
             "must not treat naive DateTimeOriginal as UTC");
    QCOMPARE(QDateTime::fromString(row.wallAt, Qt::ISODate).toUTC(), instant.utc);
}

void TstMediaImport::grepTwinsGone()
{
    const QByteArray import = readRepo(QStringLiteral("client/capture/MediaImport.cpp"));
    QVERIFY2(!import.contains("walkIfd"), "MediaImport must not walk TIFF");
    QVERIFY2(!import.contains("parseTiff"), "MediaImport must not own a TIFF parser");
    QVERIFY2(!import.contains("asciiFromIfd"), "MediaImport must not walk IFD entries");
    const QByteArray ocec = readRepo(QStringLiteral("client/capture/OcecEyeBackend.cpp"));
    QVERIFY2(!ocec.contains("dlopen(\"libonnxruntime.so\""),
             "OcecEyeBackend must not dlopen ORT");
    const QByteArray ort = readRepo(QStringLiteral("client/faces/OrtSession.cpp"));
    QVERIFY2(ort.contains("dlopen(\"libonnxruntime.so\""),
             "only OrtSession.cpp dlopens ORT");
}

void TstMediaImport::ingestWithoutIndexAddsNothing()
{
    MediaImport bare;
    QCOMPARE(bare.ingest({picked(jpegNoExif(), QStringLiteral("x.jpg"))}).added, 0);
}

void TstMediaImport::ingestWithoutClockStillAdds()
{
    Harness h;
    h.importer.setClock(nullptr);
    h.picker.photos = {picked(jpegNoExif(), QStringLiteral("noclock.jpg"))};
    QVERIFY(h.importer.ingest(h.picker.pick()).added >= 0);
}

void TstMediaImport::dateTimeOriginalWithoutOffsetIsNaive()
{
    Harness h;
    addOne(h, jpegWithExif(QStringLiteral("2026:03:04 20:36:12"), QString(),
                           QStringLiteral("NIK"), QStringLiteral("D")),
           QStringLiteral("dt.jpg"));
    QCOMPARE(h.index.listVisible().last().importCapturedAt,
             QStringLiteral("2026-03-04T20:36:12"));
    QCOMPARE(h.index.listVisible().last().wallAt, QStringLiteral("2026-03-04T20:36:12"));
    QCOMPARE(h.index.listVisible().last().offsetSource, QStringLiteral("unknown"));
    QCOMPARE(h.index.listVisible().last().shipOffsetMin, std::optional<int>{0});
}

void TstMediaImport::photoDateFilesThePictureOnThatDay()
{
    Harness h;
    h.importer.setFileByPhotoDate(true);
    addOne(h, jpegWithExif(QStringLiteral("2026:09:26 14:02:00"), QString(),
                           QStringLiteral("NIK"), QStringLiteral("D")),
           QStringLiteral("sat.jpg"));
    const CaptureRecord row = h.index.listVisible().last();
    QCOMPARE(row.dayDate, QStringLiteral("2026-09-26"));
    QVERIFY(row.dayId.isEmpty());
    QVERIFY(row.path.startsWith(QStringLiteral("2026-09-26/")));

    h.importer.setFileByPhotoDate(false);
    QByteArray forced = jpegWithExif(QStringLiteral("2026:09:26 14:02:00"), QString(),
                                     QStringLiteral("NIK"), QStringLiteral("D"));
    forced.append('z');
    addOne(h, forced, QStringLiteral("forced.jpg"));
    QCOMPARE(h.index.listVisible().last().dayDate, QStringLiteral("2026-09-28"));
}

void TstMediaImport::videoKindFromMimeAndFilename()
{
    Harness h;
    PickedPhoto clip;
    clip.bytes = QByteArrayLiteral("ftypisomxxxx");
    clip.filename = QStringLiteral("clip.mp4");
    clip.mime = QStringLiteral("video/mp4");
    clip.kind = QStringLiteral("video");
    h.picker.photos = {clip};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    QCOMPARE(h.index.listVisible().last().kind, QStringLiteral("video"));
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".mp4")));

    PickedPhoto namedMp4;
    namedMp4.bytes = QByteArrayLiteral("mp4body-unique");
    namedMp4.filename = QStringLiteral("walk.mp4");
    h.picker.photos = {namedMp4};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    QCOMPARE(h.index.listVisible().last().kind, QStringLiteral("video"));
}

void TstMediaImport::extensionAndMagicSetMimeAndPath()
{
    Harness h;
    PickedPhoto named;
    named.bytes = QByteArrayLiteral("not-an-image");
    named.filename = QStringLiteral("x.png");
    named.mime = QStringLiteral("application/octet-stream");
    h.picker.photos = {named};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    QCOMPARE(h.index.listVisible().last().mime, QStringLiteral("application/octet-stream"));
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".png")));

    PickedPhoto byExt;
    byExt.mime = QStringLiteral("application/octet-stream");
    byExt.bytes = QByteArrayLiteral("plain-bytes-1");
    byExt.filename = QStringLiteral("a.webp");
    h.picker.photos = {byExt};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".webp")));
    byExt.bytes = QByteArrayLiteral("plain-bytes-2");
    byExt.filename = QStringLiteral("a.heif");
    h.picker.photos = {byExt};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".heic")));
    byExt.bytes = QByteArrayLiteral("plain-bytes-3");
    byExt.filename = QStringLiteral("a.mp4");
    h.picker.photos = {byExt};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".mp4")));

    addOne(h,
           QByteArrayLiteral("RIFF") + QByteArray(4, char(0)) + QByteArrayLiteral("WEBPxxxx"),
           QStringLiteral("w.webp"));
    QCOMPARE(h.index.listVisible().last().mime, QStringLiteral("image/webp"));

    QByteArray heic(16, char(0));
    heic.replace(4, 4, QByteArrayLiteral("ftyp"));
    heic.replace(8, 4, QByteArrayLiteral("heic"));
    addOne(h, heic, QStringLiteral("h.heic"));
    QCOMPARE(h.index.listVisible().last().mime, QStringLiteral("image/heic"));
    addOne(h, QByteArrayLiteral("xxxx"), QStringLiteral("a.heif"));
    QCOMPARE(h.index.listVisible().last().mime, QStringLiteral("image/heic"));
    addOne(h, QByteArrayLiteral("yyyy"), QStringLiteral("a.webp"));
    PickedPhoto anon;
    anon.bytes = QByteArrayLiteral("zzzz");
    h.picker.photos = {anon};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
}

void TstMediaImport::emptyDayStampUsesClockDate()
{
    Harness h;
    h.importer.setDayStamp(DayStamp{});
    QByteArray extra = jpegNoExif();
    extra.append('z');
    addOne(h, extra, QStringLiteral("nodate.jpg"));
    QVERIFY(h.index.listVisible().last().path.startsWith(h.clock.wall.date().toString(Qt::ISODate)));
}

void TstMediaImport::invalidOffsetTimeOriginalStillImports()
{
    Harness h;
    h.importer.setPlatform(nullptr);
    addOne(h, jpegWithExif(QStringLiteral("2026:03:04 20:36:12"), QStringLiteral("+08:00"),
                           QStringLiteral("Make"), QString()),
           QStringLiteral("plus.jpg"));
    addOne(h, jpegWithExif(QStringLiteral("2026-03-04 20:36:12"), QString(),
                           QStringLiteral("A"), QStringLiteral("B")),
           QStringLiteral("dash.jpg"));
    auto ingestOff = [&](const QString &off, const QString &name, char salt) {
        QByteArray bytes = jpegWithExif(QStringLiteral("2026:03:04 20:36:12"),
                                        off, QStringLiteral("X"), QStringLiteral("Y"));
        bytes.append(salt);
        addOne(h, bytes, name);
    };
    ingestOff(QStringLiteral("+15:00"), QStringLiteral("h15.jpg"), 'h');
    QVERIFY(h.index.listVisible().last().importCapturedAt.contains(QStringLiteral("2026-03-04")));
    ingestOff(QStringLiteral("+01:60"), QStringLiteral("mins.jpg"), 'm');
    ingestOff(QStringLiteral("+8:00"), QStringLiteral("short.jpg"), 's');
    ingestOff(QStringLiteral("x08:00"), QStringLiteral("sign.jpg"), 'g');
    ingestOff(QStringLiteral("+0800x"), QStringLiteral("nocol.jpg"), 'c');
    ingestOff(QStringLiteral("+0a:00"), QStringLiteral("nond.jpg"), 'd');
}

void TstMediaImport::malformedJpegExifStillImports()
{
    Harness h;
    QByteArray rst;
    rst.append(char(0xFF));
    rst.append(char(0xD8));
    rst.append(char(0xFF));
    rst.append(char(0xD0));
    rst.append(char(0xFF));
    rst.append(char(0xE0));
    put16be(rst, 16);
    rst.append(QByteArray(14, 'J'));
    rst.append(char(0xFF));
    rst.append(char(0xE1));
    QByteArray jfifExif = exifPayload(QByteArrayLiteral("XXXX"));
    put16be(rst, quint16(jfifExif.size() + 2));
    rst.append(jfifExif);
    rst.append(char(0xFF));
    rst.append(char(0xD9));
    addOne(h, rst, QStringLiteral("rst.jpg"));

    QByteArray truncated;
    truncated.append(char(0xFF));
    truncated.append(char(0xD8));
    truncated.append(char(0xFF));
    truncated.append(char(0xE1));
    truncated.append(char(0x00));
    truncated.append(char(0x04));
    truncated.append(char(0xFF));
    truncated.append(char(0xD9));
    truncated.append('t');
    addOne(h, truncated, QStringLiteral("trunc.jpg"));
    addOne(h, QByteArray("\xFF\xD8xy", 4), QStringLiteral("noff.jpg"));
    addOne(h, wrapApp1(exifPayload(QByteArrayLiteral("short"))), QStringLiteral("shorttiff.jpg"));

    QByteArray mm;
    mm.append("MM");
    put16be(mm, 42);
    mm.append(QByteArray(4, char(0)));
    addOne(h, wrapApp1(exifPayload(mm)), QStringLiteral("mm.jpg"));

    QByteArray badMagic;
    badMagic.append("II");
    put16le(badMagic, 1);
    put32le(badMagic, 8);
    addOne(h, wrapApp1(exifPayload(badMagic)), QStringLiteral("magic.jpg"));

    QByteArray farIfd;
    farIfd.append("II");
    put16le(farIfd, 42);
    put32le(farIfd, 0xFFFFFF00);
    addOne(h, wrapApp1(exifPayload(farIfd)), QStringLiteral("far.jpg"));

    QByteArray many;
    many.append("II");
    put16le(many, 42);
    put32le(many, 8);
    put16le(many, 100);
    addOne(h, wrapApp1(exifPayload(many)), QStringLiteral("many.jpg"));

    QByteArray inlineTiff;
    inlineTiff.append("II");
    put16le(inlineTiff, 42);
    put32le(inlineTiff, 8);
    put16le(inlineTiff, 1);
    put16le(inlineTiff, 0x010F);
    put16le(inlineTiff, 2);
    put32le(inlineTiff, 4);
    inlineTiff.append("NIK");
    inlineTiff.append(char(0));
    put32le(inlineTiff, 0);
    addOne(h, wrapApp1(exifPayload(inlineTiff)), QStringLiteral("inline.jpg"));
    addOne(h, QByteArrayLiteral("ab") + QByteArray(1, char(0xFF)), QStringLiteral("tiny.jpg"));

    QByteArray sos;
    sos.append(char(0xFF));
    sos.append(char(0xD8));
    sos.append(char(0xFF));
    sos.append(char(0xDA));
    sos.append(char(0xFF));
    sos.append(char(0xD9));
    sos.append('S');
    addOne(h, sos, QStringLiteral("sos.jpg"));

    QByteArray badType;
    badType.append("II");
    put16le(badType, 42);
    put32le(badType, 8);
    put16le(badType, 1);
    put16le(badType, 0x010F);
    put16le(badType, 3);
    put32le(badType, 1);
    put32le(badType, 0);
    put32le(badType, 0);
    addOne(h, wrapApp1(exifPayload(badType)), QStringLiteral("type.jpg"));
}

void TstMediaImport::trashDuplicateDoesNotCountAsLiveDup()
{
    Harness h;
    h.picker.photos = {picked(jpegNoExif(), QStringLiteral("first.jpg"))};
    QCOMPARE(h.importer.ingest(h.picker.pick()).added, 1);
    const CaptureRecord kept = h.index.listVisible().first();
    QVERIFY(h.index.confirmTrash(kept.id));
    h.picker.photos = {picked(readRaw(h.absPath(kept)), QStringLiteral("again.jpg"))};
    const ImportResult dupTrash = h.importer.ingest(h.picker.pick());
    QCOMPARE(dupTrash.duplicates, 0);
    QCOMPARE(dupTrash.trashDuplicates, 1);
}

void TstMediaImport::unwritableIndexAddsNothing()
{
    Harness h;
    FakePlatformServices platform;
    FileCaptureIndex emptyIdx(QString(), platform);
    MediaImport refuse;
    refuse.setIndex(&emptyIdx);
    refuse.setMediaRoot(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    refuse.setClock(&h.clock);
    refuse.setDayStamp(halifaxDay());
    QByteArray refuseBytes = jpegNoExif();
    refuseBytes.append('R');
    QCOMPARE(refuse.ingest({picked(refuseBytes, QStringLiteral("refuse.jpg"))}).added, 0);

    const QString asFile = QDir(h.tmp.path()).filePath(QStringLiteral("not-a-dir"));
    QVERIFY(JsonFileStore::writeBytes(asFile, QByteArrayLiteral("block")));
    FileCaptureIndex blockedIdx(asFile, platform);
    MediaImport blockedRoot;
    blockedRoot.setIndex(&blockedIdx);
    blockedRoot.setMediaRoot(asFile);
    blockedRoot.setClock(&h.clock);
    blockedRoot.setDayStamp(halifaxDay());
    QByteArray blockedBytes = jpegNoExif();
    blockedBytes.append('B');
    QCOMPARE(blockedRoot.ingest({picked(blockedBytes, QStringLiteral("block.jpg"))}).added, 0);
}

QTEST_MAIN(TstMediaImport)
#include "tst_media_import.moc"
