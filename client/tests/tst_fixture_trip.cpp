// FixtureTrip: the JSON-to-object seam. design fixture - not sync.
//
// Parser, loader, and resolveHero. List models live on the ViewModels.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "FixtureTrip.h"
#include "HeroResolve.h"
#include "TripDataParser.h"

class TstFixtureTrip : public QObject
{
    Q_OBJECT

private slots:
    void loadsRealFixture();
    void loadNotifiesEveryReader();

    void missingKeysKeepDefaults();
    void missingListKeysKeepDefaults();
    void unreadableListKeysKeepDefaults();
    void rejectsUnparseableDate();
    void rejectsUnparseableNumber();
    void skipsNonObjectListRows();
    void failedLoadKeepsHonestBanner();

    void rejectsMissingFile();
    void rejectsMalformedJson();
    void rejectsNonObjectJson();

    void carriesTheJournalFields();

    void splitsTheClockFromTheMeridiem_data();
    void splitsTheClockFromTheMeridiem();

    void readsArtworkKeyAndDayKind();
    void omittedArtworkKeysAreEmpty();

    void loadManifestResolvesAKey();
    void loadManifestAbsentKeyIsEmpty();
    void loadManifestRejectsBadJson();
    void loadManifestRejectsMissingFile();
    void loadManifestAcceptsObjectWithoutEntries();
    void loadManifestEmitsTripChanged();
    void webpIsASupportedImageFormat();

    void resolveHeroLadder_data();
    void resolveHeroLadder();

    void instanceLoadsTheBundledFixture();

private:
    static QString writeTemp(const QString &name, const QByteArray &body);
};

QString TstFixtureTrip::writeTemp(const QString &name, const QByteArray &body)
{
    const QString path = QDir(QDir::tempPath()).filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return QString();
    f.write(body);
    f.close();
    return path;
}

void TstFixtureTrip::loadsRealFixture()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));

    QCOMPARE(fixture.data().label, QStringLiteral("design fixture - not sync"));
    QCOMPARE(fixture.data().dayNumber, 4);
    QCOMPARE(fixture.data().date, QDate(2026, 9, 29));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(fixture.data().slackMinutes, 80);
    QCOMPARE(fixture.data().allAboard, QStringLiteral("4:30"));
    QCOMPARE(fixture.data().travelMeta, QStringLiteral("18 min walk + buffer"));
    QCOMPARE(fixture.data().clockLabel, QStringLiteral("2:47"));
    QCOMPARE(fixture.data().positionLabel, QStringLiteral("GPS"));
    QCOMPARE(fixture.data().groupTitle, QStringLiteral("YOUR GROUP"));
    QCOMPARE(fixture.data().journeyProgress, 0.62);
    QCOMPARE(fixture.data().occasions.size(), 5);
}

void TstFixtureTrip::loadNotifiesEveryReader()
{
    FixtureTrip fixture(nullptr);
    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    QCOMPARE(spy.count(), 1);
}

void TstFixtureTrip::missingKeysKeepDefaults()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    const QString portBefore = fixture.data().portTitle;
    const int dayBefore = fixture.data().dayNumber;

    const QString path = writeTemp(QStringLiteral("tp-empty-obj.json"), "{}");
    QVERIFY(!path.isEmpty());
    QVERIFY(fixture.load(path));

    QCOMPARE(fixture.data().portTitle, portBefore);
    QCOMPARE(fixture.data().dayNumber, dayBefore);
    QFile::remove(path);
}

void TstFixtureTrip::missingListKeysKeepDefaults()
{
    QFile file(QStringLiteral(TP_FIXTURE_JSON));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    QVERIFY(document.isObject());

    const TripData loaded = parseTripData(document.object(), TripData{});
    QCOMPARE(loaded.occasions.size(), 5);
    QCOMPARE(loaded.groupRows.size(), 2);

    const TripData kept = parseTripData(QJsonObject{}, loaded);
    QCOMPARE(kept.occasions.size(), loaded.occasions.size());
    QCOMPARE(kept.groupRows.size(), loaded.groupRows.size());
}

void TstFixtureTrip::unreadableListKeysKeepDefaults()
{
    TripData fallback;
    fallback.occasions.push_back(Occasion{});
    fallback.groupRows.push_back(GroupRow{});

    const QJsonObject unreadable{
        {QStringLiteral("occasions"), QStringLiteral("not-an-array")},
        {QStringLiteral("groupRows"), true},
    };
    const TripData kept = parseTripData(unreadable, fallback);
    QCOMPARE(kept.occasions.size(), 1);
    QCOMPARE(kept.groupRows.size(), 1);
}

void TstFixtureTrip::rejectsUnparseableDate()
{
    TripData defaults;
    const QJsonObject obj{{QStringLiteral("date"), QStringLiteral("not-a-date")}};
    QCOMPARE(parseTripData(obj, defaults).date, defaults.date);
}

void TstFixtureTrip::rejectsUnparseableNumber()
{
    TripData defaults;
    defaults.dayCount = 16;
    defaults.dayNumber = 4;
    defaults.slackMinutes = 80;
    defaults.journeyProgress = 0.62;

    const QJsonObject obj{
        {QStringLiteral("dayCount"), QStringLiteral("sixteen")},
        {QStringLiteral("dayNumber"), QStringLiteral("four")},
        {QStringLiteral("slackMinutes"), QStringLiteral("eighty")},
        {QStringLiteral("journeyProgress"), QStringLiteral("halfway")},
    };
    const TripData parsed = parseTripData(obj, defaults);
    QCOMPARE(parsed.dayCount, 16);
    QCOMPARE(parsed.dayNumber, 4);
    QCOMPARE(parsed.slackMinutes, 80);
    QCOMPARE(parsed.journeyProgress, 0.62);
}

void TstFixtureTrip::skipsNonObjectListRows()
{
    const QJsonObject obj{
        {QStringLiteral("occasions"),
         QJsonArray{QJsonObject{{QStringLiteral("time"), QStringLiteral("1:00")},
                                {QStringLiteral("name"), QStringLiteral("Walk")}},
                    QStringLiteral("nope"), 3}},
        {QStringLiteral("groupRows"),
         QJsonArray{QJsonObject{{QStringLiteral("dot"), QStringLiteral("ok")},
                                {QStringLiteral("line"), QStringLiteral("A")}},
                    1}},
    };
    const TripData parsed = parseTripData(obj, TripData{});
    QCOMPARE(parsed.occasions.size(), 1);
    QCOMPARE(parsed.occasions.at(0).name, QStringLiteral("Walk"));
    QCOMPARE(parsed.groupRows.size(), 1);
    QCOMPARE(parsed.groupRows.at(0).line, QStringLiteral("A"));
}

void TstFixtureTrip::failedLoadKeepsHonestBanner()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(!fixture.load(QStringLiteral("sadf1sakj:/nope/escape.json")));
    QCOMPARE(fixture.data().label, QStringLiteral("fixture missing"));
    QVERIFY(fixture.data().portTitle.isEmpty());
    QCOMPARE(fixture.data().occasions.size(), 0);
    QCOMPARE(fixture.data().groupRows.size(), 0);
}

void TstFixtureTrip::rejectsMissingFile()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(!fixture.load(QStringLiteral("sadf1sakj:/nope/escape.json")));
}

void TstFixtureTrip::rejectsMalformedJson()
{
    const QString path = writeTemp(QStringLiteral("tp-bad.json"), "{ not json");
    QVERIFY(!path.isEmpty());

    FixtureTrip fixture(nullptr);
    QVERIFY(!fixture.load(path));
    QFile::remove(path);
}

void TstFixtureTrip::rejectsNonObjectJson()
{
    const QString path = writeTemp(QStringLiteral("tp-array.json"), "[1,2,3]");
    QVERIFY(!path.isEmpty());

    FixtureTrip fixture(nullptr);
    QVERIFY(!fixture.load(path));
    QFile::remove(path);
}

void TstFixtureTrip::carriesTheJournalFields()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));

    QCOMPARE(fixture.data().shipShortName, QStringLiteral("Escape"));
    QCOMPARE(fixture.data().dayCount, 16);
    QCOMPARE(fixture.data().ashoreRange, QStringLiteral("ashore 8:00 – 4:30"));
    QCOMPARE(fixture.data().postcardNote, QStringLiteral("the morning we went ashore"));
}

void TstFixtureTrip::splitsTheClockFromTheMeridiem_data()
{
    QTest::addColumn<QString>("time");
    QTest::addColumn<QString>("clock");
    QTest::addColumn<QString>("meridiem");

    QTest::newRow("morning") << "7:30 AM" << "7:30" << "am";
    QTest::newRow("afternoon") << "3:40 PM" << "3:40" << "pm";
    QTest::newRow("two digit hour") << "10:00 AM" << "10:00" << "am";
    QTest::newRow("no meridiem") << "noon" << "noon" << "";
    QTest::newRow("trailing word") << "3:40 PM sharp" << "3:40" << "pm sharp";
    QTest::newRow("empty") << "" << "" << "";
}

void TstFixtureTrip::splitsTheClockFromTheMeridiem()
{
    QFETCH(QString, time);
    QFETCH(QString, clock);
    QFETCH(QString, meridiem);

    QCOMPARE(clockOf(time), clock);
    QCOMPARE(meridiemOf(time), meridiem);
}

void TstFixtureTrip::readsArtworkKeyAndDayKind()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    QCOMPARE(fixture.data().artworkKey, QStringLiteral("day4-halifax"));
    QCOMPARE(fixture.data().dayKind, QStringLiteral("port"));
}

void TstFixtureTrip::omittedArtworkKeysAreEmpty()
{
    const QString path = writeTemp(QStringLiteral("tp-no-art.json"),
                                   R"({"portTitle":"Halifax, Canada"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QVERIFY(fixture.data().artworkKey.isEmpty());
    QVERIFY(fixture.data().dayKind.isEmpty());
    QFile::remove(path);
}

void TstFixtureTrip::loadManifestResolvesAKey()
{
    const QByteArray body = R"({
      "bundle_version": "2026.08.13.1",
      "style_version": "2026.08.1",
      "entries": {
        "day4-halifax": {
          "file": "day4-halifax.830fb332.webp",
          "w": 1080,
          "h": 720,
          "sha256": "830fb332307be40f9f6b2560024d0c097effd0d12b7c286a006877f4bd455168"
        }
      }
    })";
    const QString path = writeTemp(QStringLiteral("tp-manifest.json"), body);
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.loadManifest(path));
    const ArtworkEntry entry = fixture.manifestEntry(QStringLiteral("day4-halifax"));
    QCOMPARE(entry.file, QStringLiteral("day4-halifax.830fb332.webp"));
    QCOMPARE(entry.w, 1080);
    QCOMPARE(entry.h, 720);
    QCOMPARE(entry.sha256,
             QStringLiteral("830fb332307be40f9f6b2560024d0c097effd0d12b7c286a006877f4bd455168"));
    QFile::remove(path);
}

void TstFixtureTrip::loadManifestAbsentKeyIsEmpty()
{
    const QString path = writeTemp(QStringLiteral("tp-manifest-empty-key.json"),
                                   R"({"entries":{}})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.loadManifest(path));
    const ArtworkEntry entry = fixture.manifestEntry(QStringLiteral("day4-halifax"));
    QVERIFY(entry.file.isEmpty());
    QCOMPARE(entry.w, 0);
    QFile::remove(path);
}

void TstFixtureTrip::loadManifestRejectsBadJson()
{
    const QString path = writeTemp(QStringLiteral("tp-manifest-bad.json"), "{ not json");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(!fixture.loadManifest(path));
    QVERIFY(fixture.manifestEntry(QStringLiteral("day4-halifax")).file.isEmpty());
    QFile::remove(path);
}

void TstFixtureTrip::loadManifestRejectsMissingFile()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(!fixture.loadManifest(QStringLiteral("sadf1sakj:/nope/artwork_manifest.json")));
    QVERIFY(fixture.manifestEntry(QStringLiteral("x")).file.isEmpty());
}

void TstFixtureTrip::loadManifestAcceptsObjectWithoutEntries()
{
    const QString path = writeTemp(QStringLiteral("tp-manifest-no-entries.json"),
                                   R"({"bundle_version":"2026.08.13.1"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.loadManifest(path));
    QVERIFY(fixture.manifestEntry(QStringLiteral("day4-halifax")).file.isEmpty());
    QFile::remove(path);
}

void TstFixtureTrip::loadManifestEmitsTripChanged()
{
    FixtureTrip fixture(nullptr);
    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);

    const QString path = writeTemp(QStringLiteral("tp-manifest-emit.json"),
                                   R"({"entries":{}})");
    QVERIFY(!path.isEmpty());
    QVERIFY(fixture.loadManifest(path));
    QCOMPARE(spy.count(), 1);

    QVERIFY(!fixture.loadManifest(QStringLiteral("sadf1sakj:/nope/artwork_manifest.json")));
    QCOMPARE(spy.count(), 2);
    QFile::remove(path);
}

void TstFixtureTrip::webpIsASupportedImageFormat()
{
    const QList<QByteArray> formats = QImageReader::supportedImageFormats();
    QVERIFY2(formats.contains("webp"), "Qt kit must ship the WebP image plugin");
}

void TstFixtureTrip::resolveHeroLadder_data()
{
    QTest::addColumn<QString>("artworkKey");
    QTest::addColumn<QString>("dayKind");
    QTest::addColumn<QString>("manifestFile");
    QTest::addColumn<int>("tier");
    QTest::addColumn<QString>("relativePath");

    QTest::newRow("qrc artwork")
        << "day4-halifax" << "port" << "day4-halifax.830fb332.webp"
        << int(HeroTier::Artwork) << "artwork/day4-halifax.830fb332.webp";
    QTest::newRow("key absent uses plate")
        << "missing-key" << "port" << ""
        << int(HeroTier::Plate) << "placeholders/plate_port.webp";
    QTest::newRow("loose file is not qrc")
        << "ghost" << "port" << "tp-present.webp"
        << int(HeroTier::Plate) << "placeholders/plate_port.webp";
    QTest::newRow("missing file uses sea plate")
        << "ghost" << "sea" << "no-such-file.webp"
        << int(HeroTier::Plate) << "placeholders/plate_sea.webp";
    QTest::newRow("embark plate")
        << "" << "embark" << ""
        << int(HeroTier::Plate) << "placeholders/plate_embark.webp";
    QTest::newRow("disembark plate")
        << "" << "disembark" << ""
        << int(HeroTier::Plate) << "placeholders/plate_disembark.webp";
    QTest::newRow("empty when nothing known")
        << "" << "" << ""
        << int(HeroTier::Empty) << "";
    QTest::newRow("missing file and unknown kind")
        << "ghost" << "" << "no-such-file.webp"
        << int(HeroTier::Empty) << "";
    QTest::newRow("unknown kind")
        << "" << "cruise" << ""
        << int(HeroTier::Empty) << "";
}

void TstFixtureTrip::resolveHeroLadder()
{
    QFETCH(QString, artworkKey);
    QFETCH(QString, dayKind);
    QFETCH(QString, manifestFile);
    QFETCH(int, tier);
    QFETCH(QString, relativePath);

    TripData trip;
    trip.artworkKey = artworkKey;
    trip.dayKind = dayKind;
    QHash<QString, ArtworkEntry> manifest;
    if (!artworkKey.isEmpty() && !manifestFile.isEmpty()) {
        ArtworkEntry entry;
        entry.file = manifestFile;
        manifest.insert(artworkKey, entry);
    }

    const HeroRef ref = resolveHero(trip, manifest);
    QCOMPARE(int(ref.tier), tier);
    QCOMPARE(ref.relativePath, relativePath);
}

void TstFixtureTrip::instanceLoadsTheBundledFixture()
{
    FixtureTrip *fixture = FixtureTrip::instance();
    QVERIFY(fixture);
    QCOMPARE(fixture->data().portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(fixture->data().occasions.size(), 5);
    QCOMPARE(fixture, FixtureTrip::instance());
}

QTEST_MAIN(TstFixtureTrip)
#include "tst_fixture_trip.moc"
