// Brief 15 PR 9. Near-duplicate grouping (K40) and suggested frame (K41).
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTimeZone>

#include "capture/DuplicateGrouper.h"
#include "capture/FrameScore.h"

namespace {

QByteArray hashWithOnes(int bitCount)
{
    QByteArray hash(32, char(0));
    int left = bitCount;
    for (int i = 0; i < hash.size() && left > 0; ++i) {
        quint8 v = 0;
        for (int b = 0; b < 8 && left > 0; ++b) {
            v = quint8(v | (1u << b));
            --left;
        }
        hash[i] = char(v);
    }
    return hash;
}

QDateTime utcAt(int hour, int minute, int second)
{
    return QDateTime(QDate(2026, 9, 28), QTime(hour, minute, second), QTimeZone::UTC);
}

QByteArray jpegFill(const QColor &color, int w, int h)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(color);
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 92);
    return bytes;
}

QByteArray jpegChecker(int w, int h)
{
    QImage img(w, h, QImage::Format_RGB32);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x)
            img.setPixel(x, y, ((x + y) & 1) ? 0xffffffff : 0xff000000);
    }
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "JPEG", 92);
    return bytes;
}

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

} // namespace

class TstDuplicateGroup : public QObject
{
    Q_OBJECT

private slots:
    void hamming16Within3sGroups();
    void hamming64GroupsAndHamming65DoesNot();
    void aSharedFilenameStemNeverRelaxesTheLimit();
    void theMeasuredLimitIsCitedInTheSource();
    void fourSecondsNeverGroups();
    void groupingReadsThumbnailNeverFullDecode();
    void twoVideosStayTwoItems();
    void sharpFrameWins();
    void tieBreaksOnBytesThenInstant();
    void nonSuggestedStayListedAndCountHolds();
    void grepFailsGroupId();
    void coverageEdges();
};

void TstDuplicateGroup::hamming16Within3sGroups()
{
    HashFrame a;
    a.id = QStringLiteral("a");
    a.filename = QStringLiteral("IMG_0001.jpg");
    a.instant = utcAt(14, 3, 11);
    a.hash = hashWithOnes(0);
    HashFrame b;
    b.id = QStringLiteral("b");
    b.filename = QStringLiteral("other.jpg");
    b.instant = utcAt(14, 3, 13);
    b.hash = hashWithOnes(16);
    HashFrame c;
    c.id = QStringLiteral("c");
    c.filename = QStringLiteral("third.jpg");
    c.instant = utcAt(14, 3, 14);
    c.hash = hashWithOnes(8);

    QCOMPARE(hammingDistance(a.hash, b.hash), 16);
    const QVector<DuplicateGroup> groups = groupDuplicates({a, b, c});
    QCOMPARE(groups.size(), 1);
    QCOMPARE(groups.at(0).ids.size(), 3);
    QCOMPARE(groups.at(0).ids.at(0), QStringLiteral("a"));
}

// W1 measured 84 pairs inside the 3 s window. The near-duplicate distances ran from 0 to 145
// and the closest unrelated pair sat at 68, so the two populations overlap: 64 is the largest
// limit that grouped nothing unrelated, and it still misses 15 near-duplicate pairs. Brief 15
// section 4 settles that trade -- a wrong grouping demotes a photograph the traveler wanted, a
// missed one costs a row in the tray.
void TstDuplicateGroup::hamming64GroupsAndHamming65DoesNot()
{
    HashFrame a;
    a.id = QStringLiteral("a");
    a.filename = QStringLiteral("walk.jpg");
    a.instant = utcAt(14, 3, 11);
    a.hash = hashWithOnes(0);
    HashFrame b;
    b.id = QStringLiteral("b");
    b.filename = QStringLiteral("pier.jpg");
    b.instant = utcAt(14, 3, 12);
    b.hash = hashWithOnes(64);

    QCOMPARE(hammingDistance(a.hash, b.hash), 64);
    const QVector<DuplicateGroup> grouped = groupDuplicates({a, b});
    QCOMPARE(grouped.size(), 1);
    QCOMPARE(grouped.at(0).ids.size(), 2);

    b.hash = hashWithOnes(65);
    QCOMPARE(hammingDistance(a.hash, b.hash), 65);
    QCOMPARE(groupDuplicates({a, b}).size(), 2);
}

// The retired relaxation chopped trailing digits off the base name, so PXL_20220424_010422167
// became PXL_20220424_ and every frame shot on one day matched every other. W1 measured it
// firing on 62 of 84 pairs, unrelated ones included, and failing on the .MP motion photos it
// most needed to catch. One limit now, and a shared stem buys nothing.
void TstDuplicateGroup::aSharedFilenameStemNeverRelaxesTheLimit()
{
    HashFrame a;
    a.id = QStringLiteral("a");
    a.filename = QStringLiteral("PXL_20220424_010422167.jpg");
    a.instant = utcAt(14, 3, 11);
    a.hash = hashWithOnes(0);
    HashFrame b;
    b.id = QStringLiteral("b");
    b.filename = QStringLiteral("PXL_20220424_010424761.jpg");
    b.instant = utcAt(14, 3, 12);
    b.hash = hashWithOnes(65);
    QCOMPARE(groupDuplicates({a, b}).size(), 2);

    b.filename = QStringLiteral("PXL_20220424_010424761.MP.jpg");
    QCOMPARE(groupDuplicates({a, b}).size(), 2);
    b.hash = hashWithOnes(64);
    QCOMPARE(groupDuplicates({a, b}).size(), 1);
}

void TstDuplicateGroup::theMeasuredLimitIsCitedInTheSource()
{
    const QByteArray src = readRepo(QStringLiteral("client/capture/DuplicateGrouper.cpp"));
    QVERIFY2(!src.isEmpty(), "DuplicateGrouper.cpp is missing");
    QVERIFY2(src.contains("W1"), "the limit must cite the measurement that set it");
    QVERIFY2(!src.contains("filenamePrefixMatch"),
             "the filename relaxation was measured inert and struck");
    const QByteArray hdr = readRepo(QStringLiteral("client/capture/DuplicateGrouper.h"));
    QVERIFY2(!hdr.contains("filenamePrefixMatch"),
             "no declaration may outlive the definition");
}

void TstDuplicateGroup::fourSecondsNeverGroups()
{
    HashFrame a;
    a.id = QStringLiteral("a");
    a.filename = QStringLiteral("IMG_0001.jpg");
    a.instant = utcAt(14, 3, 11);
    a.hash = hashWithOnes(0);
    HashFrame b;
    b.id = QStringLiteral("b");
    b.filename = QStringLiteral("IMG_0002.jpg");
    b.instant = utcAt(14, 3, 15);
    b.hash = hashWithOnes(8);
    QCOMPARE(groupDuplicates({a, b}).size(), 2);
}

void TstDuplicateGroup::groupingReadsThumbnailNeverFullDecode()
{
    HashFrame a;
    a.id = QStringLiteral("a");
    a.filename = QStringLiteral("red.jpg");
    a.instant = utcAt(14, 3, 11);
    a.thumbnail = jpegFill(Qt::red, 16, 16);
    a.fullBytes = jpegFill(Qt::blue, 64, 64);
    HashFrame b;
    b.id = QStringLiteral("b");
    b.filename = QStringLiteral("red2.jpg");
    b.instant = utcAt(14, 3, 12);
    b.thumbnail = jpegFill(Qt::red, 16, 16);
    b.fullBytes = jpegFill(Qt::green, 64, 64);

    GroupDecodeStats stats;
    const QVector<DuplicateGroup> groups = groupDuplicates({a, b}, &stats);
    QCOMPARE(groups.size(), 1);
    QCOMPARE(stats.thumbnailDecodes, 2);
    QCOMPARE(stats.fullDecodes, 0);
    QVERIFY(stats.fullBytesReads == 0);
}

void TstDuplicateGroup::twoVideosStayTwoItems()
{
    HashFrame a;
    a.id = QStringLiteral("v1");
    a.filename = QStringLiteral("clip1.mp4");
    a.instant = utcAt(14, 3, 11);
    a.hash = hashWithOnes(0);
    a.isVideo = true;
    HashFrame b;
    b.id = QStringLiteral("v2");
    b.filename = QStringLiteral("clip2.mp4");
    b.instant = utcAt(14, 3, 12);
    b.hash = hashWithOnes(0);
    b.isVideo = true;
    const QVector<DuplicateGroup> groups = groupDuplicates({a, b});
    QCOMPARE(groups.size(), 2);
}

void TstDuplicateGroup::sharpFrameWins()
{
    FrameScoreInput blur;
    blur.id = QStringLiteral("blur");
    blur.laplacian = 1.0;
    blur.bytes = 9000;
    blur.instant = utcAt(14, 3, 11);
    FrameScoreInput sharp;
    sharp.id = QStringLiteral("sharp");
    sharp.laplacian = 40.0;
    sharp.bytes = 1000;
    sharp.instant = utcAt(14, 3, 10);
    const FrameSuggestion s = suggestFrames({blur, sharp});
    QCOMPARE(s.suggestedId, QStringLiteral("sharp"));
    QCOMPARE(s.listedIds.size(), 2);

    const double checker = laplacianVariance(QImage::fromData(jpegChecker(32, 32)));
    const double flat = laplacianVariance(QImage::fromData(jpegFill(Qt::gray, 32, 32)));
    QVERIFY(checker > flat);
}

void TstDuplicateGroup::tieBreaksOnBytesThenInstant()
{
    FrameScoreInput small;
    small.id = QStringLiteral("small");
    small.laplacian = 10.0;
    small.bytes = 100;
    small.instant = utcAt(14, 3, 20);
    FrameScoreInput big;
    big.id = QStringLiteral("big");
    big.laplacian = 10.0;
    big.bytes = 200;
    big.instant = utcAt(14, 3, 10);
    QCOMPARE(suggestFrames({small, big}).suggestedId, QStringLiteral("big"));

    FrameScoreInput early = big;
    early.id = QStringLiteral("early");
    early.instant = utcAt(14, 3, 10);
    FrameScoreInput late = big;
    late.id = QStringLiteral("late");
    late.instant = utcAt(14, 3, 11);
    QCOMPARE(suggestFrames({early, late}).suggestedId, QStringLiteral("late"));
}

void TstDuplicateGroup::nonSuggestedStayListedAndCountHolds()
{
    FrameScoreInput a;
    a.id = QStringLiteral("a");
    a.laplacian = 1.0;
    a.bytes = 10;
    a.instant = utcAt(14, 3, 11);
    FrameScoreInput b = a;
    b.id = QStringLiteral("b");
    b.laplacian = 2.0;
    const int before = 2;
    const FrameSuggestion s = suggestFrames({a, b});
    QCOMPARE(s.listedIds.size(), before);
    QVERIFY(s.listedIds.contains(QStringLiteral("a")));
    QVERIFY(s.listedIds.contains(QStringLiteral("b")));
    QCOMPARE(s.suggestedId, QStringLiteral("b"));
}

void TstDuplicateGroup::grepFailsGroupId()
{
    const QByteArray blob = readRepo(QStringLiteral("client/capture/DuplicateGrouper.cpp"))
        + readRepo(QStringLiteral("client/capture/DuplicateGrouper.h"))
        + readRepo(QStringLiteral("client/capture/LibraryScanner.cpp"))
        + readRepo(QStringLiteral("client/capture/LibraryScanner.h"))
        + readRepo(QStringLiteral("client/capture/AndroidLibraryScanner.cpp"))
        + readRepo(QStringLiteral("client/capture/FolderLibraryScanner.cpp"))
        + readRepo(QStringLiteral("client/capture/ScanState.cpp"));
    QVERIFY2(!blob.contains("GROUP_ID"), "GROUP_ID is not public API");
    const QByteArray grouper = readRepo(QStringLiteral("client/capture/DuplicateGrouper.cpp"));
    QVERIFY2(grouper.contains("hash is one still")
                 || grouper.contains("bursts of clips do not occur"),
             "video skip must state why video never groups");
}

void TstDuplicateGroup::coverageEdges()
{
    QCOMPARE(hammingDistance(QByteArray(31, 'x'), QByteArray(32, 'y')), 256);
    QCOMPARE(groupDuplicates({}).size(), 0);
    HashFrame singleton;
    singleton.id = QStringLiteral("s");
    singleton.instant = utcAt(14, 0, 0);
    singleton.hash = hashWithOnes(0);
    QCOMPARE(groupDuplicates({singleton}).size(), 1);
    QCOMPARE(laplacianVariance(QImage()), 0.0);
    QCOMPARE(laplacianVariance(QImage(2, 2, QImage::Format_RGB32)), 0.0);
    QCOMPARE(suggestFrames({}).suggestedId, QString());
    HashFrame odd;
    odd.id = QStringLiteral("odd");
    odd.instant = utcAt(14, 0, 0);
    odd.thumbnail = jpegFill(Qt::red, 20, 18);
    QCOMPARE(groupDuplicates({odd}).size(), 1);
    HashFrame tiny;
    tiny.id = QStringLiteral("tiny");
    tiny.instant = utcAt(14, 0, 1);
    tiny.thumbnail = jpegFill(Qt::blue, 8, 8);
    QCOMPARE(groupDuplicates({tiny}).size(), 1);
    HashFrame bad;
    bad.id = QStringLiteral("bad");
    bad.instant = utcAt(14, 0, 2);
    bad.thumbnail = QByteArrayLiteral("notimage");
    QCOMPARE(groupDuplicates({bad}).size(), 1);
    HashFrame a;
    a.id = QStringLiteral("a");
    a.instant = utcAt(14, 1, 0);
    a.hash = hashWithOnes(0);
    a.filename = QStringLiteral("IMG_1.jpg");
    HashFrame b = a;
    b.id = QStringLiteral("b");
    b.instant = utcAt(14, 1, 1);
    b.filename = QStringLiteral("IMG_2.jpg");
    HashFrame c = a;
    c.id = QStringLiteral("c");
    c.instant = utcAt(14, 1, 2);
    c.filename = QStringLiteral("IMG_3.jpg");
    QCOMPARE(groupDuplicates({a, b, c}).size(), 1);
    QCOMPARE(blockHashFromRgba(nullptr, 16, 16).size(), 32);
    unsigned char px[4] = {};
    QCOMPARE(blockHashFromRgba(px, 8, 8).size(), 32);
    HashFrame photo;
    photo.id = QStringLiteral("p");
    photo.filename = QStringLiteral("p.jpg");
    photo.instant = utcAt(14, 3, 11);
    photo.hash = hashWithOnes(0);
    HashFrame clip;
    clip.id = QStringLiteral("c");
    clip.filename = QStringLiteral("c.mp4");
    clip.instant = utcAt(14, 3, 12);
    clip.hash = hashWithOnes(0);
    clip.isVideo = true;
    QCOMPARE(groupDuplicates({photo, clip}).size(), 2);
    HashFrame dead;
    dead.id = QStringLiteral("d");
    dead.hash = hashWithOnes(0);
    QCOMPARE(groupDuplicates({dead, photo}).size(), 2);
}

QTEST_MAIN(TstDuplicateGroup)
#include "tst_duplicate_group.moc"
