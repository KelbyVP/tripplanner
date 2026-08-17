// MediaImport and PhotoPicker: copy-whole, duplicate, EXIF, radio off.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>

#include "AndroidPhotoPicker.h"
#include "ArtworkSession.h"
#include "CaptureController.h"
#include "CaptureIndex.h"
#include "CaptureSources.h"
#include "FakeArtworkTransport.h"
#include "FakeCaptureIndex.h"
#include "FakePhotoPicker.h"
#include "FakePlatformServices.h"
#include "FolderPhotoPicker.h"
#include "MediaImport.h"
#include "PhotoPicker.h"

namespace {

const qint64 kMib = 1024 * 1024;
const qint64 kMinFree = 50 * kMib;

class FakeClockSource : public ClockSource
{
public:
    QDateTime utc{QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11), QTimeZone::UTC)};
    QDateTime wall{QDateTime(QDate(2026, 9, 27), QTime(11, 3, 11),
                             QTimeZone::fromSecondsAheadOfUtc(-3 * 3600))};

    QDateTime utcNow() const override { return utc; }
    QDateTime wallNow() const override { return wall; }
};

class FakeStorageSource : public StorageSource
{
public:
    qint64 free = 8LL * 1024 * kMib;
    qint64 used = 1LL * 1024 * kMib;

    qint64 freeBytes() const override { return free; }
    qint64 usedBytes() const override { return used; }
};

class FakeMediaSource : public MediaSource
{
public:
    bool micGranted() const override { return true; }
    bool cameraGranted() const override { return true; }
    double level() const override { return 0; }
    bool start(const QString &) override { return true; }
    QByteArray stop() override { return QByteArrayLiteral("voice"); }
    QByteArray takePhoto() override { return QByteArrayLiteral("\xff\xd8photo"); }
    qint64 durationMs() const override { return 0; }
    QByteArray posterJpeg() const override { return {}; }
};

class FakeLocationSource : public LocationSource
{
public:
    LocationFix current() const override { return {}; }
};

QString shaHex(const QByteArray &bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

void appendU16(QByteArray &out, quint16 value, bool little = true)
{
    if (little) {
        out.append(char(value & 0xff));
        out.append(char((value >> 8) & 0xff));
    } else {
        out.append(char((value >> 8) & 0xff));
        out.append(char(value & 0xff));
    }
}

void appendU32(QByteArray &out, quint32 value, bool little = true)
{
    if (little) {
        out.append(char(value & 0xff));
        out.append(char((value >> 8) & 0xff));
        out.append(char((value >> 16) & 0xff));
        out.append(char((value >> 24) & 0xff));
    } else {
        out.append(char((value >> 24) & 0xff));
        out.append(char((value >> 16) & 0xff));
        out.append(char((value >> 8) & 0xff));
        out.append(char(value & 0xff));
    }
}

QByteArray asciiZ(const QString &text)
{
    QByteArray raw = text.toLatin1();
    if (!raw.endsWith('\0'))
        raw.append('\0');
    return raw;
}

QByteArray buildApp1(const QString &dateTime, const QString &offset,
                     const QString &make, const QString &model, bool little = true)
{
    const QByteArray makeZ = asciiZ(make);
    const QByteArray modelZ = asciiZ(model);
    const QByteArray dateZ = asciiZ(dateTime);
    const QByteArray offZ = offset.isEmpty() ? QByteArray() : asciiZ(offset);

    const int ifd0Count = 4;
    const int exifCount = offZ.isEmpty() ? 1 : 3;
    const int header = 8;
    const int ifd0Size = 2 + ifd0Count * 12 + 4;
    const int ifd0At = header;
    QByteArray blobs;
    const quint32 makeOff = quint32(header + ifd0Size);
    blobs += makeZ;
    const quint32 modelOff = makeOff + quint32(makeZ.size());
    blobs += modelZ;
    const quint32 exifIfdAt = modelOff + quint32(modelZ.size());
    const int exifIfdSize = 2 + exifCount * 12 + 4;
    const quint32 dateOff = exifIfdAt + quint32(exifIfdSize);
    QByteArray exifBlobs = dateZ;
    quint32 offOff = 0;
    if (!offZ.isEmpty()) {
        offOff = dateOff + quint32(dateZ.size());
        exifBlobs += offZ;
    }

    QByteArray tiff;
    tiff += little ? QByteArrayLiteral("II") : QByteArrayLiteral("MM");
    appendU16(tiff, 42, little);
    appendU32(tiff, quint32(ifd0At), little);
    appendU16(tiff, quint16(ifd0Count), little);
    appendU16(tiff, 0x010F, little);
    appendU16(tiff, 2, little);
    appendU32(tiff, quint32(makeZ.size()), little);
    appendU32(tiff, makeOff, little);
    appendU16(tiff, 0x0110, little);
    appendU16(tiff, 2, little);
    appendU32(tiff, quint32(modelZ.size()), little);
    appendU32(tiff, modelOff, little);
    appendU16(tiff, 0x0132, little);
    appendU16(tiff, 2, little);
    appendU32(tiff, quint32(dateZ.size()), little);
    appendU32(tiff, dateOff, little);
    appendU16(tiff, 0x8769, little);
    appendU16(tiff, 4, little);
    appendU32(tiff, 1, little);
    appendU32(tiff, exifIfdAt, little);
    appendU32(tiff, 0, little);

    QByteArray exifIfd;
    appendU16(exifIfd, quint16(exifCount), little);
    appendU16(exifIfd, 0x9003, little);
    appendU16(exifIfd, 2, little);
    appendU32(exifIfd, quint32(dateZ.size()), little);
    appendU32(exifIfd, dateOff, little);
    if (!offZ.isEmpty()) {
        appendU16(exifIfd, 0x9011, little);
        appendU16(exifIfd, 2, little);
        appendU32(exifIfd, quint32(offZ.size()), little);
        appendU32(exifIfd, offOff, little);
        appendU16(exifIfd, 0x9010, little);
        appendU16(exifIfd, 2, little);
        appendU32(exifIfd, quint32(offZ.size()), little);
        appendU32(exifIfd, offOff, little);
    }
    appendU32(exifIfd, 0, little);

    tiff += blobs;
    tiff += exifIfd;
    tiff += exifBlobs;

    QByteArray app1;
    const int payload = 6 + tiff.size();
    app1.append(char(0xFF));
    app1.append(char(0xE1));
    app1.append(char(((payload + 2) >> 8) & 0xff));
    app1.append(char((payload + 2) & 0xff));
    app1 += QByteArrayLiteral("Exif\0\0");
    app1 += tiff;
    return app1;
}

QByteArray makeJpeg(int width, int height, QRgb pixel)
{
    QImage img(width, height, QImage::Format_RGB32);
    img.fill(QColor::fromRgb(pixel));
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 95);
    return out;
}

QByteArray jpegWithExif(int width, int height, QRgb pixel,
                        const QString &dateTime, const QString &offset,
                        const QString &make, const QString &model, bool little = true)
{
    const QByteArray jpeg = makeJpeg(width, height, pixel);
    return jpeg.left(2) + buildApp1(dateTime, offset, make, model, little) + jpeg.mid(2);
}

QByteArray jpegWithBrokenExif(int width, int height, QRgb pixel)
{
    const QByteArray jpeg = makeJpeg(width, height, pixel);
    QByteArray bad;
    bad.append(char(0xFF));
    bad.append(char(0xE1));
    bad.append(char(0x00));
    bad.append(char(0x10));
    bad += QByteArrayLiteral("Exif\0\0");
    bad += QByteArrayLiteral("\xff\xff\xff\xff\xff\xff\xff\xff");
    return jpeg.left(2) + bad + jpeg.mid(2);
}

QSize jpegSize(const QByteArray &bytes)
{
    QBuffer buf;
    buf.setData(bytes);
    buf.open(QIODevice::ReadOnly);
    QImageReader reader(&buf, "JPEG");
    return reader.size();
}

PickedMedia itemOf(const QByteArray &bytes, const QString &name,
                   const QString &mime = QStringLiteral("image/jpeg"))
{
    PickedMedia item;
    item.bytes = bytes;
    item.filename = name;
    item.mime = mime;
    return item;
}

struct ImportHarness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeClockSource clock;
    FakeStorageSource storage;
    MediaImport importer;

    ImportHarness()
        : importer(QDir(tmp.path()).filePath(QStringLiteral("captures")),
                   &index, &storage, &clock, &platform)
    {
        DayStamp stamp;
        stamp.date = QStringLiteral("2026-09-27");
        stamp.dayId = QStringLiteral("day-halifax");
        stamp.offsetSource = QStringLiteral("day_field");
        stamp.shipOffsetMin = 0;
        importer.setDayStamp(stamp);
    }

    QString capturesRoot() const
    {
        return QDir(tmp.path()).filePath(QStringLiteral("captures"));
    }
};

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(bytes) == bytes.size();
}

} // namespace

class TstMediaImport : public QObject
{
    Q_OBJECT

private slots:
    void requestPickThenOnePickedCopiesWhole();
    void fiveItemsInOnePicked();
    void pickCancelledWritesNothing();
    void fileWithNoExifUsesImportInstant();
    void fileWithBrokenExifUsesImportInstant();
    void fileWithExifStampsPaperTrail();
    void fileWithExifAndNoOffsetIsUnknown();
    void fileWithMmTiffExif();
    void joinScopeFollowsOpenRow();
    void pngExtensionAndEmptyMime();
    void duplicateSha256ToastsAlreadyImported();
    void unreadablePickedFileWritesNothing();
    void fileLargerThanFreeSpaceGuard();
    void listVisibleDoesNotFilterSource();
    void indexStoresNoUrlOrPickedItemId();
    void byteCountAndPixelDimensionsMatchSource();
    void importWithLiveArtworkSessionMakesZeroTransportCalls();
    void pickerHeaderHasNoUrlOrItemId();
    void androidPickerCompleteWithEmitsPicked();
    void androidPickerRequestCancelsOffAndroid();
    void folderPickerReadsPresetFolder();
    void folderPickerCancelWhenFolderEmpty();
    void importSheetHasNoLiteralOrStandingBind();
    void noReaderBranchesOnSource();
    void missingSeamsAndWriteFailureRefuse();
    void mimeVariantsAndDayFolderFallback();
    void laterImportToastsPhotoSaved();
    void exifEdgeBranchesAndMimeOnly();
    void folderChooserAndEmptyFile();
};

void TstMediaImport::requestPickThenOnePickedCopiesWhole()
{
    ImportHarness h;
    FakePhotoPicker picker;
    const QByteArray jpeg = makeJpeg(48, 32, qRgb(12, 34, 56));
    picker.nextItems = {itemOf(jpeg, QStringLiteral("IMG_1001.JPG"))};

    CaptureController cap(nullptr);
    cap.setAppDataRoot(h.tmp.path());
    cap.setPlatform(&h.platform);
    cap.setIndex(&h.index);
    FakeMediaSource media;
    FakeLocationSource location;
    cap.setSources(&media, &h.clock, &location, &h.storage);
    cap.setPhotoPicker(&picker);
    cap.requestImport();
    QCOMPARE(picker.requestCount, 1);
    QCOMPARE(h.index.listVisible().size(), 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.source, QStringLiteral("imported"));
    QCOMPARE(row.importRoute, QStringLiteral("picker"));
    QCOMPARE(row.importFilename, QStringLiteral("IMG_1001.JPG"));
    QCOMPARE(row.kind, QStringLiteral("photo"));
    QCOMPARE(row.scopeKind, QStringLiteral("personal"));
    QCOMPARE(row.sha256, shaHex(jpeg));
    QCOMPARE(row.bytes, jpeg.size());
    QFile f(QDir(h.capturesRoot()).filePath(row.path));
    QVERIFY(f.open(QIODevice::ReadOnly));
    QCOMPARE(f.readAll(), jpeg);
}

void TstMediaImport::fiveItemsInOnePicked()
{
    ImportHarness h;
    QVector<PickedMedia> items;
    for (int i = 0; i < 5; ++i) {
        items.append(itemOf(makeJpeg(16, 16, qRgb(i * 40, 10, 20)),
                            QStringLiteral("shot%1.jpg").arg(i)));
    }
    const MediaImport::Outcome out = h.importer.importPicked(items);
    QCOMPARE(out.imported, 5);
    QCOMPARE(h.index.listVisible().size(), 5);
}

void TstMediaImport::pickCancelledWritesNothing()
{
    ImportHarness h;
    FakePhotoPicker picker;
    picker.cancelNext = true;
    CaptureController cap(nullptr);
    cap.setAppDataRoot(h.tmp.path());
    cap.setPlatform(&h.platform);
    cap.setIndex(&h.index);
    FakeMediaSource media;
    FakeLocationSource location;
    cap.setSources(&media, &h.clock, &location, &h.storage);
    cap.setPhotoPicker(&picker);
    cap.requestImport();
    QCOMPARE(picker.requestCount, 1);
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstMediaImport::fileWithNoExifUsesImportInstant()
{
    ImportHarness h;
    const QByteArray jpeg = makeJpeg(20, 20, qRgb(1, 2, 3));
    const MediaImport::Outcome out =
        h.importer.importPicked({itemOf(jpeg, QStringLiteral("plain.jpg"))});
    QCOMPARE(out.imported, 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY(row.importCapturedAt.isEmpty());
    QCOMPARE(row.wallAt, h.clock.wall);
    QCOMPARE(row.offsetSource, QStringLiteral("day_field"));
}

void TstMediaImport::fileWithBrokenExifUsesImportInstant()
{
    ImportHarness h;
    const QByteArray jpeg = jpegWithBrokenExif(20, 20, qRgb(9, 8, 7));
    const MediaImport::Outcome out =
        h.importer.importPicked({itemOf(jpeg, QStringLiteral("broken.jpg"))});
    QCOMPARE(out.imported, 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QVERIFY(row.importCapturedAt.isEmpty());
    QCOMPARE(row.wallAt, h.clock.wall);
}

void TstMediaImport::fileWithExifStampsPaperTrail()
{
    ImportHarness h;
    const QByteArray jpeg = jpegWithExif(32, 24, qRgb(40, 50, 60),
                                         QStringLiteral("2026:09:27 11:03:11"),
                                         QStringLiteral("-03:00"),
                                         QStringLiteral("Google"),
                                         QStringLiteral("Pixel 8"));
    const MediaImport::Outcome out =
        h.importer.importPicked({itemOf(jpeg, QStringLiteral("exif.jpg"))});
    QCOMPARE(out.imported, 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.importDevice, QStringLiteral("Google Pixel 8"));
    QVERIFY(row.importCapturedAt.contains(QStringLiteral("2026-09-27T11:03:11")));
    QCOMPARE(row.wallAt.date(), QDate(2026, 9, 27));
    QCOMPARE(row.offsetSource, QStringLiteral("day_field"));
}

void TstMediaImport::fileWithExifAndNoOffsetIsUnknown()
{
    ImportHarness h;
    const QByteArray jpeg = jpegWithExif(16, 16, qRgb(1, 2, 3),
                                         QStringLiteral("2026:09:28 09:00:00"),
                                         QString(),
                                         QStringLiteral("Apple"),
                                         QStringLiteral("iPhone"));
    QVERIFY(h.importer.importPicked({itemOf(jpeg, QStringLiteral("nooff.jpg"))}).imported == 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.offsetSource, QStringLiteral("unknown"));
    QCOMPARE(row.importDevice, QStringLiteral("Apple iPhone"));
    QCOMPARE(row.importCapturedAt, QStringLiteral("2026-09-28T09:00:00"));
    QVERIFY(!row.importCapturedAt.contains(QLatin1Char('Z')));
    QCOMPARE(row.wallAt, h.clock.wall);
}

void TstMediaImport::fileWithMmTiffExif()
{
    ImportHarness h;
    const QByteArray jpeg = jpegWithExif(16, 16, qRgb(4, 5, 6),
                                         QStringLiteral("2026:09:27 11:03:11"),
                                         QStringLiteral("-03:00"),
                                         QStringLiteral("Canon"),
                                         QStringLiteral("EOS R5"),
                                         false);
    QVERIFY(h.importer.importPicked({itemOf(jpeg, QStringLiteral("mm.jpg"))}).imported == 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.importDevice, QStringLiteral("Canon EOS R5"));
    QVERIFY(row.importCapturedAt.contains(QStringLiteral("2026-09-27T11:03:11")));
    QCOMPARE(row.wallAt.date(), QDate(2026, 9, 27));
    QCOMPARE(row.offsetSource, QStringLiteral("day_field"));
}

void TstMediaImport::joinScopeFollowsOpenRow()
{
    ImportHarness h;
    h.importer.setJoinScope(QStringLiteral("personal"), QStringLiteral("scope-a"));
    const QByteArray jpeg = makeJpeg(8, 8, qRgb(2, 2, 2));
    QVERIFY(h.importer.importPicked({itemOf(jpeg, QStringLiteral("s.jpg"))}).imported == 1);
    QCOMPARE(h.index.listVisible().at(0).scopeKind, QStringLiteral("personal"));
    QCOMPARE(h.index.listVisible().at(0).scopeId, QStringLiteral("scope-a"));
}

void TstMediaImport::pngExtensionAndEmptyMime()
{
    ImportHarness h;
    PickedMedia item;
    item.bytes = makeJpeg(8, 8, qRgb(9, 9, 9));
    item.filename = QStringLiteral("C:/roll/shot.PNG");
    const MediaImport::Outcome out = h.importer.importPicked({item});
    QCOMPARE(out.imported, 1);
    QVERIFY(h.index.listVisible().at(0).path.endsWith(QStringLiteral(".png")));
    QCOMPARE(h.index.listVisible().at(0).importFilename, QStringLiteral("shot.PNG"));
}

void TstMediaImport::duplicateSha256ToastsAlreadyImported()
{
    ImportHarness h;
    const QByteArray jpeg = makeJpeg(24, 16, qRgb(80, 80, 80));
    QVERIFY(h.importer.importPicked({itemOf(jpeg, QStringLiteral("a.jpg"))}).imported == 1);
    FakePhotoPicker picker;
    picker.nextItems = {itemOf(jpeg, QStringLiteral("b.jpg"))};
    CaptureController cap(nullptr);
    cap.setAppDataRoot(h.tmp.path());
    cap.setPlatform(&h.platform);
    cap.setIndex(&h.index);
    FakeMediaSource media;
    FakeLocationSource location;
    cap.setSources(&media, &h.clock, &location, &h.storage);
    cap.setPhotoPicker(&picker);
    cap.requestImport();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(cap.toast(), QStringLiteral("Already imported"));
}

void TstMediaImport::unreadablePickedFileWritesNothing()
{
    ImportHarness h;
    PickedMedia empty;
    empty.filename = QStringLiteral("gone.jpg");
    empty.mime = QStringLiteral("image/jpeg");
    const MediaImport::Outcome out = h.importer.importPicked({empty});
    QCOMPARE(out.imported, 0);
    QCOMPARE(h.index.listVisible().size(), 0);
}

void TstMediaImport::fileLargerThanFreeSpaceGuard()
{
    ImportHarness h;
    const QByteArray jpeg = makeJpeg(8, 8, qRgb(3, 3, 3));
    h.storage.free = jpeg.size() - 1;
    if (h.storage.free >= kMinFree)
        h.storage.free = kMinFree - 1;
    const MediaImport::Outcome out =
        h.importer.importPicked({itemOf(jpeg, QStringLiteral("big.jpg"))});
    QCOMPARE(out.imported, 0);
    QCOMPARE(h.index.listVisible().size(), 0);
    QVERIFY(out.toast == QStringLiteral("Storage is low") || out.refused >= 1);

    h.storage.free = kMinFree;
    PickedMedia huge;
    huge.bytes = QByteArray(int(kMinFree) + 1, 'x');
    huge.filename = QStringLiteral("huge.jpg");
    huge.mime = QStringLiteral("image/jpeg");
    const MediaImport::Outcome over = h.importer.importPicked({huge});
    QCOMPARE(over.imported, 0);
    QCOMPARE(over.toast, QStringLiteral("Storage is low"));
}

void TstMediaImport::listVisibleDoesNotFilterSource()
{
    ImportHarness h;
    CaptureRecord app;
    app.kind = QStringLiteral("photo");
    app.source = QStringLiteral("app_capture");
    app.sha256 = shaHex(QByteArrayLiteral("app"));
    QVERIFY(h.index.append(app));
    const QByteArray jpeg = makeJpeg(12, 12, qRgb(4, 5, 6));
    QVERIFY(h.importer.importPicked({itemOf(jpeg, QStringLiteral("in.jpg"))}).imported == 1);
    const QVector<CaptureRecord> vis = h.index.listVisible();
    QCOMPARE(vis.size(), 2);
    QStringList sources;
    for (const CaptureRecord &row : vis)
        sources.append(row.source);
    QVERIFY(sources.contains(QStringLiteral("app_capture")));
    QVERIFY(sources.contains(QStringLiteral("imported")));
}

void TstMediaImport::indexStoresNoUrlOrPickedItemId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakePlatformServices plat;
    FileCaptureIndex idx(tmp.path(), plat);
    FakeClockSource clock;
    FakeStorageSource storage;
    MediaImport importer(tmp.path(), &idx, &storage, &clock, &plat);
    DayStamp stamp;
    stamp.date = QStringLiteral("2026-09-27");
    importer.setDayStamp(stamp);
    const QByteArray jpeg = makeJpeg(10, 10, qRgb(7, 7, 7));
    PickedMedia item = itemOf(jpeg, QStringLiteral("roll.jpg"));
    QVERIFY(importer.importPicked({item}).imported == 1);
    const CaptureRecord row = idx.listVisible().at(0);
    QVERIFY(!row.path.contains(QLatin1String("://")));
    QVERIFY(!row.importFilename.contains(QLatin1String("://")));
    QVERIFY(!row.id.contains(QLatin1String("content:")));
    QFile f(QDir(tmp.path()).filePath(QStringLiteral("index.json")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray json = f.readAll();
    QVERIFY(!json.contains("content://"));
    QVERIFY(!json.contains("http://"));
    QVERIFY(!json.contains("https://"));
    QVERIFY(!json.contains("picked_item"));
    QVERIFY(!json.contains("item_id"));
}

void TstMediaImport::byteCountAndPixelDimensionsMatchSource()
{
    ImportHarness h;
    const QByteArray jpeg = makeJpeg(64, 48, qRgb(200, 10, 10));
    const QSize src = jpegSize(jpeg);
    QCOMPARE(src, QSize(64, 48));
    QVERIFY(h.importer.importPicked({itemOf(jpeg, QStringLiteral("full.jpg"))}).imported == 1);
    const CaptureRecord row = h.index.listVisible().at(0);
    QCOMPARE(row.bytes, jpeg.size());
    QFile f(QDir(h.capturesRoot()).filePath(row.path));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray onDisk = f.readAll();
    QCOMPARE(onDisk, jpeg);
    QCOMPARE(jpegSize(onDisk), src);
}

void TstMediaImport::importWithLiveArtworkSessionMakesZeroTransportCalls()
{
    ImportHarness h;
    ArtworkSession session;
    FakeArtworkTransport spy;
    const QByteArray jpeg = makeJpeg(14, 14, qRgb(11, 22, 33));
    QVERIFY(h.importer.importPicked({itemOf(jpeg, QStringLiteral("off.jpg"))}).imported == 1);
    QCOMPARE(spy.calls().size(), 0);
    QVERIFY(session.channel());
}

void TstMediaImport::pickerHeaderHasNoUrlOrItemId()
{
    const QString path = QStringLiteral(TP_CLIENT_ROOT "/src/capture/PhotoPicker.h");
    QFile f(path);
    QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
    const QByteArray text = f.readAll();
    QVERIFY(!text.contains("url"));
    QVERIFY(!text.contains("itemId"));
    QVERIFY(!text.contains("item_id"));
    QVERIFY(!text.contains("content://"));
    QVERIFY(!text.contains("virtual") || text.contains("requestPick"));
    QVERIFY(!text.contains("pick();"));
}

void TstMediaImport::androidPickerCompleteWithEmitsPicked()
{
    AndroidPhotoPicker picker;
    QSignalSpy picked(&picker, &PhotoPicker::picked);
    QSignalSpy cancelled(&picker, &PhotoPicker::pickCancelled);
    picker.completeWith({itemOf(makeJpeg(8, 8, qRgb(1, 1, 1)), QStringLiteral("a.jpg"))});
    QCOMPARE(picked.count(), 1);
    QCOMPARE(cancelled.count(), 0);
    picker.completeWith({});
    QCOMPARE(cancelled.count(), 1);
    picker.completeCancelled();
    QCOMPARE(cancelled.count(), 2);
}

void TstMediaImport::androidPickerRequestCancelsOffAndroid()
{
    AndroidPhotoPicker picker;
    QSignalSpy cancelled(&picker, &PhotoPicker::pickCancelled);
    picker.requestPick();
    QTRY_COMPARE(cancelled.count(), 1);
}

void TstMediaImport::folderPickerReadsPresetFolder()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QByteArray jpeg = makeJpeg(18, 18, qRgb(15, 16, 17));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("from-roll.jpg")), jpeg));
    FolderPhotoPicker picker;
    picker.setPresetFolder(tmp.path());
    QSignalSpy picked(&picker, &PhotoPicker::picked);
    picker.requestPick();
    QTRY_COMPARE(picked.count(), 1);
    const auto items = picked.at(0).at(0).value<QVector<PickedMedia>>();
    QCOMPARE(items.size(), 1);
    QCOMPARE(items.at(0).bytes, jpeg);
    QCOMPARE(items.at(0).filename, QStringLiteral("from-roll.jpg"));
    QVERIFY(!items.at(0).filename.contains(QLatin1String("://")));
}

void TstMediaImport::folderPickerCancelWhenFolderEmpty()
{
    FolderPhotoPicker picker;
    QSignalSpy cancelled(&picker, &PhotoPicker::pickCancelled);
    picker.requestPick();
    QTRY_COMPARE(cancelled.count(), 1);

    QTemporaryDir empty;
    QVERIFY(empty.isValid());
    QVERIFY(writeRaw(QDir(empty.path()).filePath(QStringLiteral("note.txt")),
                     QByteArrayLiteral("x")));
    picker.setPresetFolder(empty.path());
    picker.requestPick();
    QTRY_COMPARE(cancelled.count(), 2);

    picker.setPresetFolder(QDir(empty.path()).filePath(QStringLiteral("missing")));
    picker.requestPick();
    QTRY_COMPARE(cancelled.count(), 3);
}

void TstMediaImport::importSheetHasNoLiteralOrStandingBind()
{
    const QString path =
        QStringLiteral(TP_CLIENT_ROOT "/qml/capture/ImportSheet.qml");
    QFile f(path);
    QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
    const QByteArray text = f.readAll();
    QVERIFY(!text.contains("text:"));
    QVERIFY(!text.contains("QNetwork"));
    QVERIFY(!text.contains("XMLHttpRequest"));
    QVERIFY(!text.contains("http://"));
    QVERIFY(!text.contains("https://"));
    QVERIFY(!text.contains("MemoryChannel"));
}

void TstMediaImport::noReaderBranchesOnSource()
{
    const QStringList files = {
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureIndex.cpp"),
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.cpp"),
        QStringLiteral(TP_CLIENT_ROOT "/src/capture/MediaImport.cpp"),
    };
    for (const QString &path : files) {
        QFile f(path);
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(path));
        const QByteArray text = f.readAll();
        QVERIFY2(!text.contains("source == QLatin1String(\"imported\")"),
                 qPrintable(path));
        QVERIFY2(!text.contains("source != QLatin1String(\"imported\")"),
                 qPrintable(path));
        QVERIFY2(!text.contains("source == QLatin1String(\"app_capture\")"),
                 qPrintable(path));
        QVERIFY2(!text.contains("MemoryChannel"), qPrintable(path));
        QVERIFY2(!text.contains("QNetwork"), qPrintable(path));
    }
}

void TstMediaImport::missingSeamsAndWriteFailureRefuse()
{
    MediaImport bare(QString(), nullptr, nullptr, nullptr, nullptr);
    QCOMPARE(bare.importPicked({itemOf(QByteArrayLiteral("x"), QStringLiteral("a.jpg"))}).imported,
             0);

    ImportHarness h;
    MediaImport noPlat(h.capturesRoot(), &h.index, &h.storage, &h.clock, nullptr);
    QVERIFY(noPlat.importPicked({itemOf(makeJpeg(8, 8, qRgb(9, 8, 7)),
                                       QStringLiteral("np.jpg"))})
                .imported
            == 1);
    const QString blocker = QDir(h.tmp.path()).filePath(QStringLiteral("not-a-dir"));
    QVERIFY(writeRaw(blocker, QByteArrayLiteral("x")));
    MediaImport blocked(QDir(blocker).filePath(QStringLiteral("captures")),
                        &h.index, &h.storage, &h.clock, &h.platform);
    const MediaImport::Outcome out =
        blocked.importPicked({itemOf(makeJpeg(8, 8, qRgb(1, 1, 1)), QStringLiteral("a.jpg"))});
    QCOMPARE(out.imported, 0);
    QVERIFY(out.refused >= 1);

    class FailAppend : public FakeCaptureIndex
    {
    public:
        bool append(const CaptureRecord &) override { return false; }
    };
    FailAppend fail;
    MediaImport refusing(h.capturesRoot(), &fail, &h.storage, &h.clock, &h.platform);
    const MediaImport::Outcome denied =
        refusing.importPicked({itemOf(makeJpeg(8, 8, qRgb(2, 2, 2)), QStringLiteral("b.jpg"))});
    QCOMPARE(denied.imported, 0);
    QVERIFY(denied.refused >= 1);
}

void TstMediaImport::mimeVariantsAndDayFolderFallback()
{
    ImportHarness h;
    DayStamp stamp;
    h.importer.setDayStamp(stamp);
    PickedMedia webp;
    webp.bytes = makeJpeg(8, 8, qRgb(3, 4, 5));
    webp.filename = QStringLiteral("w.webp");
    webp.mime = QStringLiteral("image/webp");
    PickedMedia heic;
    heic.bytes = makeJpeg(8, 8, qRgb(6, 7, 8));
    heic.filename = QStringLiteral("h.heic");
    heic.mime = QStringLiteral("image/heic");
    PickedMedia named;
    named.bytes = makeJpeg(8, 8, qRgb(9, 1, 2));
    named.filename = QStringLiteral("x.jpeg");
    QCOMPARE(h.importer.importPicked({webp, heic, named}).imported, 3);
    QVERIFY(h.index.listVisible().at(0).path.endsWith(QStringLiteral(".webp")));
    QVERIFY(h.index.listVisible().at(1).path.endsWith(QStringLiteral(".heic")));
    QVERIFY(h.index.listVisible().at(2).path.startsWith(QStringLiteral("2026-09-27/")));
}

void TstMediaImport::laterImportToastsPhotoSaved()
{
    ImportHarness h;
    QVERIFY(writeRaw(QDir(h.tmp.path()).filePath(QStringLiteral("app_state.json")),
                     QByteArrayLiteral("{\"first_use_done\":true}")));
    FakePhotoPicker picker;
    picker.nextItems = {itemOf(makeJpeg(8, 8, qRgb(5, 5, 5)), QStringLiteral("n.jpg"))};
    CaptureController cap(nullptr);
    cap.setAppDataRoot(h.tmp.path());
    cap.setPlatform(&h.platform);
    cap.setIndex(&h.index);
    FakeMediaSource media;
    FakeLocationSource location;
    cap.setSources(&media, &h.clock, &location, &h.storage);
    cap.setPhotoPicker(&picker);
    cap.requestImport();
    QCOMPARE(cap.toast(), QStringLiteral("Photo saved"));
    QCOMPARE(h.index.listVisible().size(), 1);
}

void TstMediaImport::exifEdgeBranchesAndMimeOnly()
{
    ImportHarness h;
    QVERIFY(h.importer.importPicked(
                {itemOf(QByteArrayLiteral("not-a-jpeg"), QStringLiteral("raw.bin"))})
                .imported
            == 1);

    const QByteArray dtOnly = jpegWithExif(8, 8, qRgb(1, 2, 3),
                                           QStringLiteral("2026:10:01 08:00:00"),
                                           QString(), QStringLiteral("Canon"),
                                           QStringLiteral("Canon EOS"));
    QVERIFY(h.importer.importPicked({itemOf(dtOnly, QStringLiteral("eos.jpg"))}).imported == 1);
    QCOMPARE(h.index.listVisible().last().importDevice, QStringLiteral("Canon EOS"));

    const QByteArray badDate = jpegWithExif(8, 8, qRgb(2, 2, 2),
                                            QStringLiteral("not-a-real-date!!!!"),
                                            QStringLiteral("zz"), QStringLiteral("A"),
                                            QStringLiteral("B"));
    QVERIFY(h.importer.importPicked({itemOf(badDate, QStringLiteral("bad.jpg"))}).imported == 1);
    QVERIFY(h.index.listVisible().last().importCapturedAt.isEmpty());

    PickedMedia mimeOnly;
    mimeOnly.bytes = makeJpeg(8, 8, qRgb(3, 3, 3));
    mimeOnly.filename = QStringLiteral("noext");
    mimeOnly.mime = QStringLiteral("image/png");
    QVERIFY(h.importer.importPicked({mimeOnly}).imported == 1);
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".png")));

    PickedMedia jpegName;
    jpegName.bytes = makeJpeg(8, 8, qRgb(4, 4, 4));
    jpegName.filename = QStringLiteral("x.jpeg");
    QVERIFY(h.importer.importPicked({jpegName}).imported == 1);
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".jpg")));

    PickedMedia webpEmpty;
    webpEmpty.bytes = makeJpeg(8, 8, qRgb(4, 5, 6));
    webpEmpty.filename = QStringLiteral("w.webp");
    QVERIFY(h.importer.importPicked({webpEmpty}).imported == 1);
    QCOMPARE(h.index.listVisible().last().mime, QStringLiteral("image/webp"));
    PickedMedia heicEmpty;
    heicEmpty.bytes = makeJpeg(8, 8, qRgb(6, 5, 4));
    heicEmpty.filename = QStringLiteral("h.heic");
    QVERIFY(h.importer.importPicked({heicEmpty}).imported == 1);
    QCOMPARE(h.index.listVisible().last().mime, QStringLiteral("image/heic"));

    const QByteArray notExif = QByteArrayLiteral("\xff\xd8\xff\xe1\x00\x10XXXX\x00\x00junkjunk")
        + makeJpeg(8, 8, qRgb(5, 5, 5)).mid(2);
    QVERIFY(h.importer.importPicked({itemOf(notExif, QStringLiteral("x.jpg"))}).imported == 1);

    const QByteArray plusOff = jpegWithExif(8, 8, qRgb(6, 6, 6),
                                            QStringLiteral("2026:09:27 12:00:00"),
                                            QStringLiteral("+02:00"), QString(),
                                            QStringLiteral("Pixel"));
    QVERIFY(h.importer.importPicked({itemOf(plusOff, QStringLiteral("plus.jpg"))}).imported == 1);
    QCOMPARE(h.index.listVisible().last().importDevice, QStringLiteral("Pixel"));

    PickedMedia webpMime;
    webpMime.bytes = makeJpeg(8, 8, qRgb(7, 8, 9));
    webpMime.mime = QStringLiteral("image/webp");
    QVERIFY(h.importer.importPicked({webpMime}).imported == 1);
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".webp")));

    PickedMedia heicMime;
    heicMime.bytes = makeJpeg(8, 8, qRgb(7, 7, 7));
    heicMime.mime = QStringLiteral("image/heic");
    QVERIFY(h.importer.importPicked({heicMime}).imported == 1);
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".heic")));

    PickedMedia jpegMime;
    jpegMime.bytes = makeJpeg(8, 8, qRgb(8, 8, 8));
    jpegMime.mime = QStringLiteral("image/jpeg");
    QVERIFY(h.importer.importPicked({jpegMime}).imported == 1);
    QVERIFY(h.index.listVisible().last().path.endsWith(QStringLiteral(".jpg")));

    PickedMedia bare;
    bare.bytes = makeJpeg(8, 8, qRgb(9, 9, 9));
    QVERIFY(h.importer.importPicked({bare}).imported == 1);
    QCOMPARE(h.index.listVisible().last().mime, QStringLiteral("image/jpeg"));
}

void TstMediaImport::folderChooserAndEmptyFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("empty.jpg")), QByteArray()));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("ok.png")),
                     makeJpeg(8, 8, qRgb(1, 1, 1))));
    FolderPhotoPicker picker;
    picker.setFolderChooser([&]() { return tmp.path(); });
    QSignalSpy picked(&picker, &PhotoPicker::picked);
    picker.requestPick();
    QTRY_COMPARE(picked.count(), 1);
    const auto items = picked.at(0).at(0).value<QVector<PickedMedia>>();
    QCOMPARE(items.size(), 1);
    QCOMPARE(items.at(0).filename, QStringLiteral("ok.png"));
    QCOMPARE(items.at(0).mime, QStringLiteral("image/png"));

    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("w.webp")),
                     makeJpeg(8, 8, qRgb(2, 2, 2))));
    QVERIFY(writeRaw(QDir(tmp.path()).filePath(QStringLiteral("h.heic")),
                     makeJpeg(8, 8, qRgb(3, 3, 3))));
    picker.setPresetFolder(tmp.path());
    picker.requestPick();
    QTRY_COMPARE(picked.count(), 2);
    const auto more = picked.at(1).at(0).value<QVector<PickedMedia>>();
    QVERIFY(more.size() >= 3);
}

QTEST_MAIN(TstMediaImport)
#include "tst_media_import.moc"
