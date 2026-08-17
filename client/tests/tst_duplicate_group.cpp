// DuplicateGrouper + FrameScore: blockhash, Hamming, sharpness.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QTimeZone>

#include "DuplicateGrouper.h"
#include "FrameScore.h"

class TstDuplicateGroup : public QObject
{
    Q_OBJECT

private slots:
    void threeFramesHamming16Group();
    void hamming32NeedsPrefix();
    void fourSecondsNeverGroup();
    void videosNeverGroup();
    void hashesThumbnailNotFullBytes();
    void sharpFrameWins();
    void tieBreaksOnBytesThenInstant();
    void nonSuggestedStayListed();
    void grouperSourceNeverDecodesFull();
    void hashThumbnailOddSizeUsesPrecisePath();
    void prefixMatchStripsDirectoryAndEmptyHash();
    void laplacianOnTinyAndEmptySuggest();
};

namespace {

QByteArray hashWithDistance(const QByteArray &base, int dist)
{
    QByteArray h = base;
    if (h.size() < 32)
        h = QByteArray(32, char(0));
    for (int i = 0; i < dist; ++i) {
        const int byte = i / 8;
        const int bit = i % 8;
        h[byte] = char(uchar(h[byte]) ^ (1 << bit));
    }
    return h;
}

QDateTime t0()
{
    return QDateTime(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC);
}

GroupableFrame frame(const QString &id, const QByteArray &hash, int plusMs,
                     const QString &name = QStringLiteral("IMG_0001.jpg"))
{
    GroupableFrame f;
    f.id = id;
    f.filename = name;
    f.instant = t0().addMSecs(plusMs);
    f.hashBits = hash;
    f.byteSize = 1000;
    return f;
}

QByteArray pngSolid(int w, int h, QRgb rgb)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(QColor::fromRgb(rgb));
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return out;
}

QByteArray pngChecker(int w, int h)
{
    QImage img(w, h, QImage::Format_RGB32);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x)
            img.setPixel(x, y, ((x + y) & 1) ? qRgb(255, 255, 255) : qRgb(0, 0, 0));
    }
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return out;
}

} // namespace

void TstDuplicateGroup::threeFramesHamming16Group()
{
    const QByteArray base(32, char(0x55));
    DuplicateGrouper g;
    const QVector<DuplicateGroup> groups = g.group({
        frame(QStringLiteral("a"), base, 0),
        frame(QStringLiteral("b"), hashWithDistance(base, 16), 1000),
        frame(QStringLiteral("c"), hashWithDistance(base, 8), 2000),
    });
    QCOMPARE(groups.size(), 1);
    QCOMPARE(groups.at(0).memberIds.size(), 3);
}

void TstDuplicateGroup::hamming32NeedsPrefix()
{
    const QByteArray base(32, char(0x55));
    DuplicateGrouper g;
    const QVector<DuplicateGroup> split = g.group({
        frame(QStringLiteral("a"), base, 0, QStringLiteral("shot.jpg")),
        frame(QStringLiteral("b"), hashWithDistance(base, 32), 500, QStringLiteral("other.jpg")),
    });
    QCOMPARE(split.size(), 2);

    const QVector<DuplicateGroup> joined = g.group({
        frame(QStringLiteral("a"), base, 0, QStringLiteral("IMG_0001.jpg")),
        frame(QStringLiteral("b"), hashWithDistance(base, 32), 500, QStringLiteral("IMG_0002.jpg")),
    });
    QCOMPARE(joined.size(), 1);
    QCOMPARE(joined.at(0).memberIds.size(), 2);
}

void TstDuplicateGroup::fourSecondsNeverGroup()
{
    const QByteArray base(32, char(0x11));
    DuplicateGrouper g;
    const QVector<DuplicateGroup> groups = g.group({
        frame(QStringLiteral("a"), base, 0),
        frame(QStringLiteral("b"), base, 4000),
    });
    QCOMPARE(groups.size(), 2);
}

void TstDuplicateGroup::videosNeverGroup()
{
    const QByteArray base(32, char(0x22));
    GroupableFrame a = frame(QStringLiteral("v1"), base, 0, QStringLiteral("a.mp4"));
    GroupableFrame b = frame(QStringLiteral("v2"), base, 1000, QStringLiteral("b.mp4"));
    a.isVideo = true;
    b.isVideo = true;
    DuplicateGrouper g;
    QCOMPARE(g.group({a, b}).size(), 2);
    GroupableFrame photo = a;
    photo.isVideo = false;
    photo.id = QStringLiteral("p");
    QCOMPARE(g.group({photo, b}).size(), 2);
}

void TstDuplicateGroup::hashesThumbnailNotFullBytes()
{
    const QByteArray thumb = pngSolid(64, 64, qRgb(10, 20, 30));
    QImage split(64, 64, QImage::Format_RGB32);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x)
            split.setPixel(x, y, x < 32 ? qRgb(0, 0, 0) : qRgb(255, 255, 255));
    }
    QByteArray other;
    QBuffer otherBuf(&other);
    otherBuf.open(QIODevice::WriteOnly);
    split.save(&otherBuf, "PNG");
    GroupableFrame a;
    a.id = QStringLiteral("t");
    a.filename = QStringLiteral("a.jpg");
    a.instant = t0();
    a.thumbnail = thumb;
    const QByteArray fromThumb = DuplicateGrouper::hashThumbnail(thumb);
    const QByteArray fromOther = DuplicateGrouper::hashThumbnail(other);
    QVERIFY(fromThumb != fromOther);
    QVERIFY(!fromThumb.isEmpty());
    QCOMPARE(fromThumb.size(), 32);
}

void TstDuplicateGroup::sharpFrameWins()
{
    QImage sharp(32, 32, QImage::Format_RGB32);
    QImage blur(32, 32, QImage::Format_RGB32);
    blur.fill(Qt::gray);
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x)
            sharp.setPixel(x, y, ((x + y) & 1) ? qRgb(255, 255, 255) : qRgb(0, 0, 0));
    }
    QVERIFY(FrameScore::laplacianVariance(sharp) > FrameScore::laplacianVariance(blur));
    QVector<ScoredFrame> frames;
    ScoredFrame a;
    a.id = QStringLiteral("blur");
    a.laplacian = FrameScore::laplacianVariance(blur);
    a.bytes = 9000;
    a.instant = t0();
    ScoredFrame b;
    b.id = QStringLiteral("sharp");
    b.laplacian = FrameScore::laplacianVariance(sharp);
    b.bytes = 1000;
    b.instant = t0().addSecs(-1);
    frames << a << b;
    QCOMPARE(FrameScore::suggest(frames), QStringLiteral("sharp"));
}

void TstDuplicateGroup::tieBreaksOnBytesThenInstant()
{
    ScoredFrame a;
    a.id = QStringLiteral("small");
    a.laplacian = 10;
    a.bytes = 100;
    a.instant = t0().addSecs(10);
    ScoredFrame b;
    b.id = QStringLiteral("big");
    b.laplacian = 10;
    b.bytes = 200;
    b.instant = t0();
    QCOMPARE(FrameScore::suggest({a, b}), QStringLiteral("big"));

    ScoredFrame c = b;
    c.id = QStringLiteral("later");
    c.instant = t0().addSecs(5);
    QCOMPARE(FrameScore::suggest({b, c}), QStringLiteral("later"));
}

void TstDuplicateGroup::nonSuggestedStayListed()
{
    const QByteArray base(32, char(0x33));
    DuplicateGrouper g;
    const QVector<DuplicateGroup> groups = g.group({
        frame(QStringLiteral("a"), base, 0),
        frame(QStringLiteral("b"), hashWithDistance(base, 4), 200),
    });
    QCOMPARE(groups.size(), 1);
    QCOMPARE(groups.at(0).memberIds.size(), 2);
}

void TstDuplicateGroup::hashThumbnailOddSizeUsesPrecisePath()
{
    const QByteArray odd = pngSolid(20, 20, qRgb(40, 50, 60));
    const QByteArray hash = DuplicateGrouper::hashThumbnail(odd);
    QCOMPARE(hash.size(), 32);
    QVERIFY(DuplicateGrouper::hashThumbnail({}).isEmpty());
    QVERIFY(DuplicateGrouper::hashThumbnail(QByteArrayLiteral("not-an-image")).isEmpty());
    QImage clear(64, 64, QImage::Format_RGBA8888);
    clear.fill(qRgba(0, 0, 0, 0));
    QByteArray png;
    QBuffer buf(&png);
    buf.open(QIODevice::WriteOnly);
    clear.save(&buf, "PNG");
    QCOMPARE(DuplicateGrouper::hashThumbnail(png).size(), 32);
}

void TstDuplicateGroup::prefixMatchStripsDirectoryAndEmptyHash()
{
    QVERIFY(DuplicateGrouper::prefixMatch(QStringLiteral("roll/IMG_1.jpg"),
                                          QStringLiteral("roll/IMG_2.jpg")));
    QVERIFY(!DuplicateGrouper::prefixMatch(QStringLiteral("a.jpg"), QStringLiteral("b.jpg")));
    GroupableFrame a;
    a.id = QStringLiteral("x");
    a.instant = {};
    a.hashBits = QByteArray(32, char(1));
    GroupableFrame b = a;
    b.id = QStringLiteral("y");
    DuplicateGrouper g;
    QCOMPARE(g.group({a, b}).size(), 2);
}

void TstDuplicateGroup::laplacianOnTinyAndEmptySuggest()
{
    QCOMPARE(FrameScore::laplacianVariance(QImage()), 0);
    QImage tiny(2, 2, QImage::Format_RGB32);
    tiny.fill(Qt::black);
    QCOMPARE(FrameScore::laplacianVariance(tiny), 0);
    QVERIFY(FrameScore::suggest({}).isEmpty());
}

void TstDuplicateGroup::grouperSourceNeverDecodesFull()
{
    QFile f(QStringLiteral(TP_CLIENT_ROOT "/src/capture/DuplicateGrouper.cpp"));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(!text.contains("QImageReader"));
    QVERIFY(!text.contains("decodeFull"));
    QVERIFY(!text.contains("fullBytes"));
    QVERIFY(!text.contains("GROUP_ID"));
    QVERIFY(!text.contains("MemoryChannel"));
}

QTEST_MAIN(TstDuplicateGroup)
#include "tst_duplicate_group.moc"
