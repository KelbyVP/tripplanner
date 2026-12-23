// FixtureTrip: the JSON-to-object seam. design fixture - not sync.
//
// Parser, loader, and resolveHero. List models live on the ViewModels.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QSignalSpy>
#include <QFile>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "HeroResolve.h"
#include "ITripRepository.h"
#include "TripDataParser.h"

class TstFixtureTrip : public QObject
{
    Q_OBJECT

private slots:
    void loadsRealFixture();
    void instanceDaysMatchBundledFixture();
    void fixtureDaysStaySeventeenWithoutC45ClosingPage();
    void loadNotifiesEveryReader();

    void daysArrayLoadsNDays();
    void dayCountMatchesDaysArrayOnBundledFixture();
    void daysArrayOverridesLyingDayCount();
    void singleObjectRootKeepsParsedDayCount();
    void singleObjectRootMissingDayCountIsOne();
    void missingDaysKeyParsesRootAsOnePage();
    void unreadableDaysKeepsFallback();
    void firstLoadOfUnreadableDaysProjectsEmpty();
    void isLiveDayFalseWhenLiveDateIsMissing();
    void emptyDaysCannotPage();
    void liveDateSelectsHalifax();
    void readsLiveDate();

    void selectPrevNextClampAtEnds();
    void selectLiveDayReturnsToHalifax();
    void selectDateOnTheSelectedDayIsANoOpWithNoEmit();
    void selectDateMovesTheDayAndEmitsOnce();
    void selectDateMissKeepsTheDayAndReturnsFalse();
    void selectDateRejectsAnInvalidDate();
    void tripChangedEmitsOnRealChangeOnly();
    void dataAfterNextDayIsSydney();

    void missingKeysKeepDefaults();
    void missingListKeysKeepDefaults();
    void unreadableListKeysKeepDefaults();
    void rejectsUnparseableDate();
    void rejectsUnparseableNumber();
    void skipsNonObjectListRows();
    void parsesOccasionArtworkFields();
    void failedLoadKeepsHonestBanner();

    void rejectsMissingFile();
    void rejectsMalformedJson();
    void rejectsNonObjectJson();

    void carriesTheJournalFields();

    void carriesTheStructuredAshorePair();
    void dayRowCarriesTheAshoreMinutes();
    void absentAshoreKeysLeaveTheMinutesAbsent();
    void anUnpaddedAshoreTimeLeavesTheMinutesAbsent();

    void carriesTheHalifaxShipTimeOffset();
    void anAbsentShipTimeOffsetStaysAbsent();
    void anUnreadableShipTimeOffsetStaysAbsent();
    void aZeroShipTimeOffsetIsPresent();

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
    void loadCaptionsManifestResolvesADate();
    void loadCaptionsManifestDoesNotClearArtwork();
    void loadCaptionsManifestRejectsBadJson();
    void loadCaptionsManifestRejectsMissingFile();
    void captionEntryMissIsEmpty();
    void webpIsASupportedImageFormat();
    void loadAsyncAppliesBundledFixture();
    void loadAsyncIgnoresMissingFile();
    void loadAsyncIgnoresBadJson();
    void loadAsyncParsesObjectWithoutDays();
    void todayDateSelectsThatDay();
    void anInjectedClockSelectsThatDay();
    void packingTravelerReadsThePlan();

    void resolveHeroLadder_data();
    void resolveHeroLadder();

    void instanceLoadsTheBundledFixture();
    void fixtureAndTripDataHaveNoCountryOrPortNameKeys();
    void loadsFullJourneyFixture();
    void catalogFixtureKeyLoadsThatFixture();
    void catalogFixtureKeyAfterASynthesizedTripLoadsThatFixture();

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
    QCOMPARE(fixture.data().dayNumber, 3);
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));
    QCOMPARE(fixture.data().liveDate, QDate(2026, 9, 28));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(fixture.data().slackMinutes, 80);
    QCOMPARE(fixture.data().allAboard, QStringLiteral("4:30"));
    QCOMPARE(fixture.data().travelMeta, QStringLiteral("17 min walk + buffer"));
    QCOMPARE(fixture.data().clockLabel, QStringLiteral("2:47"));
    QCOMPARE(fixture.data().positionLabel, QStringLiteral("GPS"));
    QCOMPARE(fixture.data().groupTitle, QStringLiteral("YOUR GROUP"));
    QCOMPARE(fixture.data().journeyProgress, 0.62);
    QCOMPARE(fixture.data().occasions.size(), 4);
    QVERIFY(fixture.isLiveDay());

    while (fixture.canGoPrev())
        fixture.selectPrevDay();
    int dayCount = 1;
    while (fixture.canGoNext()) {
        fixture.selectNextDay();
        ++dayCount;
    }
    QCOMPARE(dayCount, 17);
    QCOMPARE(fixture.data().date, QDate(2026, 10, 12));
}

void TstFixtureTrip::instanceDaysMatchBundledFixture()
{
    FixtureTrip *trip = FixtureTrip::instance();
    QVERIFY(trip);
    QCOMPARE(trip->days().size(), 17);
    QCOMPARE(trip->data().portTitle, QStringLiteral("Halifax, Canada"));
}

void TstFixtureTrip::fixtureDaysStaySeventeenWithoutC45ClosingPage()
{
    FixtureTrip *trip = FixtureTrip::instance();
    QVERIFY(trip);
    QCOMPARE(trip->days().size(), 17);
    FixtureRepository repo(trip);
    QCOMPARE(repo.days().size(), 17);
    for (const DayRow &row : repo.days())
        QVERIFY(row.date != QDate(2026, 10, 13));
    QCOMPARE(repo.days().last().date, QDate(2026, 10, 12));
}

void TstFixtureTrip::loadNotifiesEveryReader()
{
    FixtureTrip fixture(nullptr);
    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    QCOMPARE(spy.count(), 1);
}

static QByteArray threeDayBody()
{
    return R"({
      "label": "design fixture - not sync",
      "shipShortName": "Escape",
      "dayCount": 17,
      "liveDate": "2026-09-28",
      "days": [
        {"date":"2026-09-26","dayNumber":1,"dayKind":"embark","portTitle":"New York, USA"},
        {"date":"2026-09-28","dayNumber":3,"dayKind":"port","portTitle":"Halifax, Canada","artworkKey":"day4-halifax","leaveBy":"3:05"},
        {"date":"2026-09-29","dayNumber":4,"dayKind":"port","portTitle":"Sydney NS, Canada","leaveBy":"3:00"}
      ]
    })";
}

void TstFixtureTrip::daysArrayLoadsNDays()
{
    const QJsonObject root{
        {QStringLiteral("days"),
         QJsonArray{
             QJsonObject{{QStringLiteral("date"), QStringLiteral("2026-09-26")},
                         {QStringLiteral("portTitle"), QStringLiteral("New York, USA")}},
             QStringLiteral("skip-me"),
             QJsonObject{{QStringLiteral("date"), QStringLiteral("2026-09-28")},
                         {QStringLiteral("portTitle"), QStringLiteral("Halifax, Canada")}},
             QJsonObject{{QStringLiteral("date"), QStringLiteral("2026-09-29")},
                         {QStringLiteral("portTitle"), QStringLiteral("Sydney NS, Canada")}},
         }},
    };
    QVector<TripData> days;
    QVERIFY(parseDays(root, &days));
    QCOMPARE(days.size(), 3);
    QCOMPARE(days.at(0).portTitle, QStringLiteral("New York, USA"));
    QCOMPARE(days.at(1).portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(days.at(2).portTitle, QStringLiteral("Sydney NS, Canada"));
}

void TstFixtureTrip::dayCountMatchesDaysArrayOnBundledFixture()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));

    while (fixture.canGoPrev())
        fixture.selectPrevDay();
    int daysInArray = 1;
    while (fixture.canGoNext()) {
        fixture.selectNextDay();
        ++daysInArray;
    }
    QCOMPARE(fixture.data().dayCount, daysInArray);
    QCOMPARE(fixture.data().dayCount, 17);
    QCOMPARE(fixture.days().size(), 17);
    QCOMPARE(fixture.days().at(0).portTitle, QStringLiteral("New York, USA"));
    QCOMPARE(fixture.days().at(2).portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(fixture.days().at(16).portTitle, QStringLiteral("Barcelona, Spain"));
}

void TstFixtureTrip::daysArrayOverridesLyingDayCount()
{
    const QString path = writeTemp(QStringLiteral("tp-lying-daycount.json"),
                                   R"({"dayCount":99,"days":[{"date":"2026-09-26"},{"date":"2026-09-27"}]})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().dayCount, 2);
    QFile::remove(path);
}

void TstFixtureTrip::singleObjectRootKeepsParsedDayCount()
{
    const QString path = writeTemp(QStringLiteral("tp-one-daycount.json"),
                                   R"({"dayCount":16,"date":"2026-09-28"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().dayCount, 16);
    QVERIFY(!fixture.canGoPrev());
    QVERIFY(!fixture.canGoNext());
    QFile::remove(path);
}

void TstFixtureTrip::singleObjectRootMissingDayCountIsOne()
{
    const QString path = writeTemp(QStringLiteral("tp-one-no-daycount.json"),
                                   R"({"date":"2026-09-28","portTitle":"Halifax, Canada"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().dayCount, 1);
    QFile::remove(path);
}

void TstFixtureTrip::missingDaysKeyParsesRootAsOnePage()
{
    const QString path = writeTemp(QStringLiteral("tp-one-page.json"),
                                   R"({"date":"2026-09-28","portTitle":"Halifax, Canada","dayNumber":3})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));
    QCOMPARE(fixture.data().dayNumber, 3);
    QVERIFY(!fixture.canGoPrev());
    QVERIFY(!fixture.canGoNext());
    QFile::remove(path);
}

void TstFixtureTrip::unreadableDaysKeepsFallback()
{
    QVector<TripData> days;
    QVERIFY(parseDays(QJsonDocument::fromJson(threeDayBody()).object(), &days));
    QCOMPARE(days.size(), 3);

    const QJsonObject unreadable{{QStringLiteral("days"), QStringLiteral("not-an-array")}};
    QVERIFY(!parseDays(unreadable, &days));
    QCOMPARE(days.size(), 3);
    QCOMPARE(days.at(1).portTitle, QStringLiteral("Halifax, Canada"));

    const QString first = writeTemp(QStringLiteral("tp-days-ok.json"), threeDayBody());
    QVERIFY(!first.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(first));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QVERIFY(fixture.canGoPrev());
    QVERIFY(fixture.canGoNext());

    const QString bad = writeTemp(QStringLiteral("tp-days-bad.json"),
                                  R"({"days":"nope","portTitle":"should-not-replace-days"})");
    QVERIFY(!bad.isEmpty());
    QVERIFY(fixture.load(bad));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QVERIFY(fixture.canGoPrev());
    QVERIFY(fixture.canGoNext());
    fixture.selectNextDay();
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Sydney NS, Canada"));
    QFile::remove(first);
    QFile::remove(bad);
}

void TstFixtureTrip::firstLoadOfUnreadableDaysProjectsEmpty()
{
    const QString path = writeTemp(QStringLiteral("tp-days-nope-first.json"),
                                   R"({"days":"nope"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QVERIFY(fixture.data().portTitle.isEmpty());
    QVERIFY(!fixture.data().date.isValid());
    QFile::remove(path);
}

void TstFixtureTrip::isLiveDayFalseWhenLiveDateIsMissing()
{
    const QString path = writeTemp(QStringLiteral("tp-no-live-date.json"),
                                   R"({"date":"2026-09-28","portTitle":"Halifax, Canada"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QVERIFY(!fixture.data().liveDate.isValid());
    QVERIFY(!fixture.isLiveDay());
    QFile::remove(path);
}

void TstFixtureTrip::emptyDaysCannotPage()
{
    const QString path = writeTemp(QStringLiteral("tp-days-nope-page.json"),
                                   R"({"days":"nope","liveDate":"2026-09-28"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QVERIFY(!fixture.canGoPrev());
    QVERIFY(!fixture.canGoNext());
    QVERIFY(!fixture.isLiveDay());

    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    fixture.selectNextDay();
    QCOMPARE(spy.count(), 0);
    QVERIFY(fixture.data().portTitle.isEmpty());
    QVERIFY(!fixture.data().date.isValid());
    QFile::remove(path);
}

void TstFixtureTrip::liveDateSelectsHalifax()
{
    const QString path = writeTemp(QStringLiteral("tp-live-halifax.json"), threeDayBody());
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));
    QCOMPARE(fixture.data().liveDate, QDate(2026, 9, 28));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(fixture.data().dayNumber, 3);
    QVERIFY(fixture.isLiveDay());
    QVERIFY(fixture.canGoPrev());
    QVERIFY(fixture.canGoNext());
    QFile::remove(path);
}

void TstFixtureTrip::readsLiveDate()
{
    const QJsonObject obj{{QStringLiteral("liveDate"), QStringLiteral("2026-09-28")}};
    QCOMPARE(parseTripHeader(obj, TripHeader{}).liveDate, QDate(2026, 9, 28));
}

void TstFixtureTrip::selectPrevNextClampAtEnds()
{
    const QString path = writeTemp(QStringLiteral("tp-clamp.json"), threeDayBody());
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));

    while (fixture.canGoPrev())
        fixture.selectPrevDay();
    QCOMPARE(fixture.data().date, QDate(2026, 9, 26));
    QVERIFY(!fixture.canGoPrev());

    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    fixture.selectPrevDay();
    QCOMPARE(spy.count(), 0);
    QCOMPARE(fixture.data().date, QDate(2026, 9, 26));

    while (fixture.canGoNext())
        fixture.selectNextDay();
    QCOMPARE(fixture.data().date, QDate(2026, 9, 29));
    QVERIFY(!fixture.canGoNext());

    const int afterWalk = spy.count();
    fixture.selectNextDay();
    QCOMPARE(spy.count(), afterWalk);
    QCOMPARE(fixture.data().date, QDate(2026, 9, 29));
    QFile::remove(path);
}

void TstFixtureTrip::selectLiveDayReturnsToHalifax()
{
    const QString path = writeTemp(QStringLiteral("tp-select-live.json"), threeDayBody());
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    fixture.selectNextDay();
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Sydney NS, Canada"));
    QVERIFY(!fixture.isLiveDay());

    fixture.selectLiveDay();
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QVERIFY(fixture.isLiveDay());
    QFile::remove(path);
}

// Brief 10 K25 (1): selectDate on the already-selected day does not project and
// does not emit. First paint on Halifax takes this path, so a repaint that
// syncs the fixture to the visible date must cost nothing.
void TstFixtureTrip::selectDateOnTheSelectedDayIsANoOpWithNoEmit()
{
    const QString path = writeTemp(QStringLiteral("tp-select-date-noop.json"), threeDayBody());
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));

    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    QVERIFY(fixture.selectDate(QDate(2026, 9, 28)));
    QCOMPARE(spy.count(), 0);
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));
    QFile::remove(path);
}

void TstFixtureTrip::selectDateMovesTheDayAndEmitsOnce()
{
    const QString path = writeTemp(QStringLiteral("tp-select-date-hit.json"), threeDayBody());
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));

    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    QVERIFY(fixture.selectDate(QDate(2026, 9, 29)));
    QCOMPARE(spy.count(), 1);
    QCOMPARE(fixture.data().date, QDate(2026, 9, 29));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Sydney NS, Canada"));
    QFile::remove(path);
}

// K14: a miss must not move the fixture. The caller empties the occasion list
// rather than paint another day's events.
void TstFixtureTrip::selectDateMissKeepsTheDayAndReturnsFalse()
{
    const QString path = writeTemp(QStringLiteral("tp-select-date-miss.json"), threeDayBody());
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));

    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    QVERIFY(!fixture.selectDate(QDate(2026, 10, 5)));
    QCOMPARE(spy.count(), 0);
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));
    QFile::remove(path);
}

void TstFixtureTrip::selectDateRejectsAnInvalidDate()
{
    const QString path = writeTemp(QStringLiteral("tp-select-date-bad.json"), threeDayBody());
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));

    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    QVERIFY(!fixture.selectDate(QDate()));
    QCOMPARE(spy.count(), 0);
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));
    QFile::remove(path);
}

void TstFixtureTrip::tripChangedEmitsOnRealChangeOnly()
{
    const QString path = writeTemp(QStringLiteral("tp-emit.json"), threeDayBody());
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));

    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    fixture.selectNextDay();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Sydney NS, Canada"));

    fixture.selectLiveDay();
    QCOMPARE(spy.count(), 2);
    QVERIFY(fixture.isLiveDay());

    fixture.selectLiveDay();
    QCOMPARE(spy.count(), 2);

    while (fixture.canGoPrev())
        fixture.selectPrevDay();
    const int atStart = spy.count();
    fixture.selectPrevDay();
    QCOMPARE(spy.count(), atStart);
    QFile::remove(path);
}

void TstFixtureTrip::dataAfterNextDayIsSydney()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));

    fixture.selectNextDay();
    QCOMPARE(fixture.data().date, QDate(2026, 9, 29));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Sydney NS, Canada"));
    QCOMPARE(fixture.data().dayNumber, 4);
    QCOMPARE(fixture.data().dayKind, QStringLiteral("port"));
    QVERIFY(fixture.data().artworkKey.isEmpty());
    QVERIFY(!fixture.isLiveDay());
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
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    QCOMPARE(fixture.data().occasions.size(), 4);
    QCOMPARE(fixture.data().groupRows.size(), 2);

    const TripData kept = parseTripData(QJsonObject{}, fixture.data());
    QCOMPARE(kept.occasions.size(), fixture.data().occasions.size());
    QCOMPARE(kept.groupRows.size(), fixture.data().groupRows.size());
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
    QCOMPARE(parsed.occasions.at(0).artworkKey, QString());
    QCOMPARE(parsed.occasions.at(0).dayId, QString());
    QCOMPARE(parsed.groupRows.size(), 1);
    QCOMPARE(parsed.groupRows.at(0).line, QStringLiteral("A"));
}

void TstFixtureTrip::parsesOccasionArtworkFields()
{
    const QJsonObject obj{
        {QStringLiteral("occasions"),
         QJsonArray{QJsonObject{
             {QStringLiteral("time"), QStringLiteral("8:00 AM")},
             {QStringLiteral("name"), QStringLiteral("Breakfast")},
             {QStringLiteral("artworkKey"), QStringLiteral("occ-breakfast")},
             {QStringLiteral("dayId"), QStringLiteral("day4")},
             {QStringLiteral("start"), QStringLiteral("08:00")},
             {QStringLiteral("id"), QStringLiteral("occ1")},
         }}},
    };
    const TripData parsed = parseTripData(obj, TripData{});
    QCOMPARE(parsed.occasions.size(), 1);
    QCOMPARE(parsed.occasions.at(0).artworkKey, QStringLiteral("occ-breakfast"));
    QCOMPARE(parsed.occasions.at(0).dayId, QStringLiteral("day4"));
    QCOMPARE(parsed.occasions.at(0).start, QStringLiteral("08:00"));
    QCOMPARE(parsed.occasions.at(0).id, QStringLiteral("occ1"));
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
    QCOMPARE(fixture.data().dayCount, 17);
    QCOMPARE(fixture.data().ashoreRange, QStringLiteral("ashore 8:00 – 4:30"));
    QCOMPARE(fixture.data().postcardNote, QStringLiteral("the morning we went ashore"));
}

void TstFixtureTrip::carriesTheStructuredAshorePair()
{
    // Brief 12 K12. The structured pair joins the fixture; the display strings
    // beside it do not move. allAboard stays "4:30" because LeaveByViewModel
    // and tst_hero_chrome read that one, and ashoreRange stays the authored
    // sentence because the fixture arm still paints it verbatim.
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));

    QCOMPARE(fixture.data().gangwayOpen, QStringLiteral("08:00"));
    QCOMPARE(fixture.data().allAboardHhmm, QStringLiteral("16:30"));
    QCOMPARE(fixture.data().allAboard, QStringLiteral("4:30"));
    QCOMPARE(fixture.data().ashoreRange, QStringLiteral("ashore 8:00 – 4:30"));
}

void TstFixtureTrip::dayRowCarriesTheAshoreMinutes()
{
    // The fixture path's one parse site. A clock reaches the domain row as
    // minutes; a duration reaches it as a plain int, because a duration has a
    // meaningful zero and a clock does not.
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));

    const DayRow row = dayRowFrom(fixture.data());
    QCOMPARE(row.gangwayOpenMin, std::optional<int>(480));
    QCOMPARE(row.allAboardMin, std::optional<int>(990));
    // The fixture carries no arrival, so this stays absent rather than 00:00.
    QVERIFY(!row.arrivalMin.has_value());
    QVERIFY(!row.tender);
    QCOMPARE(row.tenderOutMin, 0);
    QCOMPARE(row.tenderBackMin, 0);
    QCOMPARE(row.gangwayQueueMin, 0);
}

void TstFixtureTrip::absentAshoreKeysLeaveTheMinutesAbsent()
{
    // A sea day, or any day the curator left alone. Absent must read as absent,
    // never as midnight: 00:00 is a real clock and would paint a window.
    const QString path = writeTemp(QStringLiteral("tp-no-ashore.json"),
                                   R"({"portTitle":"Halifax, Canada"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QVERIFY(fixture.data().gangwayOpen.isEmpty());
    QVERIFY(fixture.data().allAboardHhmm.isEmpty());

    const DayRow row = dayRowFrom(fixture.data());
    QVERIFY(!row.gangwayOpenMin.has_value());
    QVERIFY(!row.allAboardMin.has_value());
    QFile::remove(path);
}

void TstFixtureTrip::anUnpaddedAshoreTimeLeavesTheMinutesAbsent()
{
    // Brief 05 K12: the server refuses an unpadded "8:00", so the client must
    // not rescue one. The value is present and unusable, and the row says so by
    // staying absent - which is what makes the ashore sentence disappear rather
    // than paint half of itself.
    const QString path = writeTemp(QStringLiteral("tp-unpadded-ashore.json"),
                                   R"({"gangwayOpen":"8:00","allAboardHhmm":"4:30"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().gangwayOpen, QStringLiteral("8:00"));

    const DayRow row = dayRowFrom(fixture.data());
    QVERIFY(!row.gangwayOpenMin.has_value());
    QVERIFY(!row.allAboardMin.has_value());
    QFile::remove(path);
}

void TstFixtureTrip::carriesTheHalifaxShipTimeOffset()
{
    // Brief 13 C1. The Halifax day carries the real 2026-09-28 offset, so the
    // fixture path runs the same engine code as the live path instead of being
    // exempted from K7. -180 is ESCAPE_SHIP_TIME_OFFSET_MIN for that date.
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));

    QCOMPARE(fixture.data().segmentTimeOffsetMin, std::optional<int>(-180));
    const DayRow row = dayRowFrom(fixture.data());
    QCOMPARE(row.segmentTimeOffsetMin, std::optional<int>(-180));
}

void TstFixtureTrip::anAbsentShipTimeOffsetStaysAbsent()
{
    // The other sixteen days carry no offset, which is what exercises K7's
    // blocked clock from the same fixture. Absent must not read as 0: UTC is a
    // real offset and would paint a clock that looks right and is wrong.
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    QVERIFY(fixture.selectPrevDay());
    QCOMPARE(fixture.data().dayKind, QStringLiteral("sea"));

    QVERIFY(!fixture.data().segmentTimeOffsetMin.has_value());
    QVERIFY(!dayRowFrom(fixture.data()).segmentTimeOffsetMin.has_value());
}

void TstFixtureTrip::anUnreadableShipTimeOffsetStaysAbsent()
{
    const QString path = writeTemp(QStringLiteral("tp-bad-offset.json"),
                                   R"({"segmentTimeOffsetMin":"minus three hours"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QVERIFY(!fixture.data().segmentTimeOffsetMin.has_value());
    QFile::remove(path);
}

void TstFixtureTrip::aZeroShipTimeOffsetIsPresent()
{
    // The boundary that forced a second helper: integer() conflates absent with
    // its fallback, and 0 is a legal offset that must read as present-and-zero.
    const QString path = writeTemp(QStringLiteral("tp-zero-offset.json"),
                                   R"({"segmentTimeOffsetMin":0})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().segmentTimeOffsetMin, std::optional<int>(0));
    QCOMPARE(dayRowFrom(fixture.data()).segmentTimeOffsetMin, std::optional<int>(0));
    QFile::remove(path);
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

void TstFixtureTrip::loadCaptionsManifestResolvesADate()
{
    const QByteArray body = R"({
      "bundle_version": "2026.08.14.1",
      "voice_version": "2026.08.1",
      "entries": {
        "2026-09-28": {
          "text": "We sat on the rail.",
          "words": 5,
          "chars": 19,
          "sha256": "abc",
          "caption_id": "c1",
          "subject_key": "days:2026-09-28"
        }
      }
    })";
    const QString path = writeTemp(QStringLiteral("tp-captions.json"), body);
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.loadCaptionsManifest(path));
    const CaptionEntry entry = fixture.captionEntry(QDate(2026, 9, 28));
    QCOMPARE(entry.text, QStringLiteral("We sat on the rail."));
    QCOMPARE(entry.sha256, QStringLiteral("abc"));
    QCOMPARE(entry.subjectKey, QStringLiteral("days:2026-09-28"));
    QFile::remove(path);
}

void TstFixtureTrip::loadCaptionsManifestDoesNotClearArtwork()
{
    const QString art = writeTemp(QStringLiteral("tp-art-keep.json"),
                                  R"({"entries":{"day4-halifax":{"file":"x.webp","w":1,"h":1,"sha256":"aa"}}})");
    const QString caps = writeTemp(QStringLiteral("tp-cap-keep.json"),
                                   R"({"entries":{}})");
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.loadManifest(art));
    QCOMPARE(fixture.manifestEntry(QStringLiteral("day4-halifax")).file,
             QStringLiteral("x.webp"));
    QVERIFY(fixture.loadCaptionsManifest(caps));
    QCOMPARE(fixture.manifestEntry(QStringLiteral("day4-halifax")).file,
             QStringLiteral("x.webp"));
    QFile::remove(art);
    QFile::remove(caps);
}

void TstFixtureTrip::loadCaptionsManifestRejectsBadJson()
{
    const QString path = writeTemp(QStringLiteral("tp-captions-bad.json"), "{ not json");
    FixtureTrip fixture(nullptr);
    QVERIFY(!fixture.loadCaptionsManifest(path));
    QVERIFY(fixture.captionEntry(QDate(2026, 9, 28)).text.isEmpty());
    QFile::remove(path);
}

void TstFixtureTrip::loadCaptionsManifestRejectsMissingFile()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(!fixture.loadCaptionsManifest(QStringLiteral("sadf1sakj:/nope/captions_manifest.json")));
}

void TstFixtureTrip::captionEntryMissIsEmpty()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.captionEntry(QDate()).text.isEmpty());
    QVERIFY(fixture.captionEntry(QDate(2026, 1, 1)).text.isEmpty());
}

void TstFixtureTrip::webpIsASupportedImageFormat()
{
    const QList<QByteArray> formats = QImageReader::supportedImageFormats();
    QVERIFY2(formats.contains("webp"), "Qt kit must ship the WebP image plugin");
}

void TstFixtureTrip::loadAsyncAppliesBundledFixture()
{
    FixtureTrip fixture(nullptr);
    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    fixture.loadAsync(QStringLiteral(TP_FIXTURE_JSON));
    QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QVERIFY(!fixture.data().occasions.isEmpty());
}

void TstFixtureTrip::loadAsyncIgnoresMissingFile()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    const QString before = fixture.data().portTitle;
    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    fixture.loadAsync(QStringLiteral("sadf1sakj:/nope/missing.json"));
    QTest::qWait(500);
    QCOMPARE(spy.count(), 0);
    QCOMPARE(fixture.data().portTitle, before);
}

void TstFixtureTrip::loadAsyncIgnoresBadJson()
{
    const QString path = writeTemp(QStringLiteral("tp-async-bad.json"), "{ not json");
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    const QString before = fixture.data().portTitle;
    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    fixture.loadAsync(path);
    QTest::qWait(500);
    QCOMPARE(spy.count(), 0);
    QCOMPARE(fixture.data().portTitle, before);
    QFile::remove(path);
}

void TstFixtureTrip::loadAsyncParsesObjectWithoutDays()
{
    const QString path = writeTemp(QStringLiteral("tp-async-one.json"),
                                   R"({"date":"2026-09-28","portTitle":"Halifax, Canada"})");
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QSignalSpy spy(&fixture, &FixtureTrip::tripChanged);
    fixture.loadAsync(path);
    QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 1, 5000);
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(fixture.data().dayCount, 1);
    QFile::remove(path);
}

void TstFixtureTrip::todayDateSelectsThatDay()
{
    const QString iso = QDate::currentDate().toString(Qt::ISODate);
    const QByteArray body = QStringLiteral("{\"date\":\"%1\",\"portTitle\":\"Today\"}").arg(iso).toUtf8();
    const QString path = writeTemp(QStringLiteral("tp-today.json"), body);
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().date, QDate::currentDate());
    QFile::remove(path);
}

void TstFixtureTrip::anInjectedClockSelectsThatDay()
{
    const QJsonObject root{
        {QStringLiteral("days"),
         QJsonArray{
             QJsonObject{{QStringLiteral("date"), QStringLiteral("2026-09-26")},
                         {QStringLiteral("portTitle"), QStringLiteral("New York, USA")}},
             QJsonObject{{QStringLiteral("date"), QStringLiteral("2026-09-28")},
                         {QStringLiteral("portTitle"), QStringLiteral("Halifax, Canada")}},
         }},
    };
    const QString path = writeTemp(QStringLiteral("tp-clock-day.json"),
                                   QJsonDocument(root).toJson(QJsonDocument::Compact));
    QVERIFY(!path.isEmpty());
    FixtureTrip fixture(nullptr);
    const QDateTime wall(QDate(2026, 9, 28), QTime(11, 5), QTimeZone::UTC);
    FixedClock clock(wall);
    fixture.setClock(clock);
    QVERIFY(fixture.load(path));
    QCOMPARE(fixture.data().date, QDate(2026, 9, 28));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));
    QFile::remove(path);
}

void TstFixtureTrip::packingTravelerReadsThePlan()
{
    const QString stringPath = writeTemp(
        QStringLiteral("tp-pack-string.json"),
        R"({"date":"2026-09-28","packingPlans":[{"traveler":"kelby"}]})");
    FixtureTrip stringTrip(nullptr);
    QVERIFY(stringTrip.load(stringPath));
    FixtureRepository stringRepo(&stringTrip);
    QCOMPARE(stringRepo.packingPlans().size(), 1);
    QCOMPARE(stringRepo.packingTravelerId(), QStringLiteral("kelby"));
    stringRepo.setPackingTravelerId(QStringLiteral("kelby"));
    QCOMPARE(stringRepo.packingTravelerId(), QStringLiteral("kelby"));
    QVERIFY(stringRepo.inTownWindows().isEmpty());
    QFile::remove(stringPath);

    const QString objectPath = writeTemp(
        QStringLiteral("tp-pack-object.json"),
        R"({"date":"2026-09-28","packingPlans":[{"traveler":{"id":"jill"}}]})");
    FixtureTrip objectTrip(nullptr);
    QVERIFY(objectTrip.load(objectPath));
    FixtureRepository objectRepo(&objectTrip);
    QCOMPARE(objectRepo.packingTravelerId(), QStringLiteral("jill"));
    QFile::remove(objectPath);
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
    QCOMPARE(fixture->data().occasions.size(), 4);
    QCOMPARE(fixture, FixtureTrip::instance());
}

void TstFixtureTrip::fixtureAndTripDataHaveNoCountryOrPortNameKeys()
{
    QFile f(QStringLiteral(TP_FIXTURE_JSON));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    QVERIFY(doc.isObject());
    const QJsonObject root = doc.object();
    QVERIFY(!root.contains(QStringLiteral("country")));
    QVERIFY(!root.contains(QStringLiteral("place_name")));
    QVERIFY(root.contains(QStringLiteral("days")));
    const QJsonArray days = root.value(QStringLiteral("days")).toArray();
    QVERIFY(!days.isEmpty());
    for (const QJsonValue &value : days) {
        QVERIFY(value.isObject());
        const QJsonObject day = value.toObject();
        QVERIFY(day.contains(QStringLiteral("portTitle")));
        QVERIFY(!day.contains(QStringLiteral("country")));
        QVERIFY(!day.contains(QStringLiteral("place_name")));
    }

    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    QVERIFY(!fixture.data().portTitle.isEmpty());
}

void TstFixtureTrip::loadsFullJourneyFixture()
{
    const QString fullJourneyPath = QDir(QStringLiteral(TP_CLIENT_ROOT)).filePath(QStringLiteral("fixtures/escape_full_journey.json"));
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(fullJourneyPath));
    QCOMPARE(fixture.days().size(), 22);
    QCOMPARE(fixture.days().first().date, QDate(2026, 9, 23));
    QCOMPARE(fixture.days().last().date, QDate(2026, 10, 14));
    QCOMPARE(fixture.packingPlans().size(), 4);
}

void TstFixtureTrip::catalogFixtureKeyLoadsThatFixture()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    QCOMPARE(fixture.data().portTitle, QStringLiteral("Halifax, Canada"));

    fixture.applyCatalogTrip(QStringLiteral("road-1"), QStringLiteral("West"),
                             QStringLiteral("road"), QDate(2027, 5, 10), QDate(2027, 5, 15),
                             QStringLiteral("roadtrip_west"), QStringLiteral("Car"));

    QCOMPARE(fixture.days().size(), 6);
    QCOMPARE(fixture.days().first().portTitle, QStringLiteral("I-90 west, USA"));
}

void TstFixtureTrip::catalogFixtureKeyAfterASynthesizedTripLoadsThatFixture()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    fixture.applyCatalogTrip(QStringLiteral("synth"), QStringLiteral("Stay"),
                             QStringLiteral("flight_hotel"), QDate(2026, 1, 1), QDate(2026, 1, 3),
                             QString(), QStringLiteral("Plane"));
    QVERIFY(!fixture.days().isEmpty());
    QVERIFY(fixture.days().first().portTitle != QStringLiteral("I-90 west, USA"));

    fixture.applyCatalogTrip(QStringLiteral("road-1"), QStringLiteral("West"),
                             QStringLiteral("road"), QDate(2027, 5, 10), QDate(2027, 5, 15),
                             QStringLiteral("roadtrip_west"), QStringLiteral("Car"));

    QCOMPARE(fixture.days().size(), 6);
    QCOMPARE(fixture.days().first().portTitle, QStringLiteral("I-90 west, USA"));
}

QTEST_MAIN(TstFixtureTrip)
#include "tst_fixture_trip.moc"
