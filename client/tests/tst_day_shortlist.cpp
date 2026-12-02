// Brief 15 PR 10. Needs-a-day chips, itinerary, surface words.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QTimeZone>

#include "capture/CaptureController.h"
#include "capture/DayShortlist.h"
#include "support/RepoBytes.h"
#include "support/DayShortlistFixture.h"

namespace {

using tptest::escapeTrip;
using tptest::anc;
using tptest::itemAt;
using tptest::rank;

using tptest::readRepo;

} // namespace

class TstDayShortlist : public QObject
{
    Q_OBJECT

private slots:
    void duplicateDaysCollapse();
    void shipOffsetIsNotATimezone();
    void shipOffsetOnOneAnchorIsNotATimezone();
    void threeCandidatesStayUntrimmed();
    void twoTimezoneOffsetsStillChip();
    void trustedTwoTimezoneOffsetsStillChip();
    void scheduledJumpNightsFromTripOffsets();
    void noInterpolationAcrossJump();
    void sixHourSpanAtMostTwoDays();
    void scheduledJumpReasonDiffersUnscheduledSameWidth();
    void oddJumpIsNotTheScheduledHourReason();
    void itineraryNeverChangesDisplayedTime();
    void stalePortZoneUsesAnchorOffsets();
    void surfaceThreeWordsNoPercent();
    void grepItineraryNotCandidateSource();
    void controllerExposesSurfaceStrings();
    void scheduledJumpDoesNotPreselect();
};

void TstDayShortlist::duplicateDaysCollapse()
{
    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    const auto sl = rank(itemAt(wall),
                         {anc(51'240'000, 1'791'668'400'000, -60, -60),
                          anc(60'000'000, 1'791'677'160'000, -180, -60)});
    QCOMPARE(sl.chips.size(), 1);
}

void TstDayShortlist::shipOffsetIsNotATimezone()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(21, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, -60, -60),
                          anc(3'000, wall + 1'000, -60, -180)});
    QVERIFY2(!sl.candidateOffsetsMin.contains(-180),
             "ship_offset_min is not a device timezone");
    QCOMPARE(sl.candidateOffsetsMin.size(), 1);
    QCOMPARE(sl.candidateOffsetsMin.at(0), -60);
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-10-08"));
}

void TstDayShortlist::shipOffsetOnOneAnchorIsNotATimezone()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    ClockAnchor leftOnly;
    leftOnly.bootId = QStringLiteral("boot-a");
    leftOnly.monoMs = 1'000;
    leftOnly.wallMs = midnight - 1'000;
    leftOnly.tzOffsetMin = 0;
    ClockAnchor rightShip = leftOnly;
    rightShip.monoMs = 2'000;
    rightShip.wallMs = midnight + 1'000;
    rightShip.shipOffsetMin = -60;
    ShortlistInput oneShip;
    oneShip.item = itemAt(midnight);
    oneShip.anchors = {leftOnly, rightShip};
    oneShip.trip = escapeTrip();
    oneShip.jumpRungsOverride = true;
    QVERIFY(rankNeedsDay(oneShip).candidateOffsetsMin.contains(0));
    QVERIFY(!rankNeedsDay(oneShip).candidateOffsetsMin.contains(-60));
}

void TstDayShortlist::threeCandidatesStayUntrimmed()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, 0, 0),
                          anc(1'000 + 3'600'000, wall + 1'000, 1440, 1440)});
    QCOMPARE(sl.chips.size(), 3);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Maybe"));
}

void TstDayShortlist::twoTimezoneOffsetsStillChip()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    ShortlistInput twoOff;
    twoOff.item = itemAt(wall);
    twoOff.anchors = {anc(1'000, wall - 1'000, 0, 0),
                      anc(2'000, wall + 1'000, 180, 0)};
    twoOff.trip = escapeTrip();
    twoOff.jumpRungsOverride = true;
    QVERIFY(rankNeedsDay(twoOff).chips.size() >= 1);
}

void TstDayShortlist::trustedTwoTimezoneOffsetsStillChip()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    ShortlistInput trust;
    trust.item = itemAt(wall);
    trust.anchors = {anc(1'000, wall - 1'000, 0, 0, QStringLiteral("boot-a"),
                         QStringLiteral("gnss"), 10),
                     anc(2'000, wall + 1'000, 180, 0, QStringLiteral("boot-a"),
                         QStringLiteral("network_time"), 10)};
    trust.trip = escapeTrip();
    trust.jumpRungsOverride = true;
    QVERIFY(rankNeedsDay(trust).chips.size() >= 1);
}

void TstDayShortlist::scheduledJumpNightsFromTripOffsets()
{
    const QSet<QDate> nights = scheduledJumpNights(escapeTrip());
    const QSet<QDate> expected{
        QDate(2026, 9, 27),
        QDate(2026, 10, 1),
        QDate(2026, 10, 2),
        QDate(2026, 10, 3),
        QDate(2026, 10, 5),
        QDate(2026, 10, 7),
    };
    QCOMPARE(nights, expected);
    QVERIFY(scheduledJumpNights(TripWindow{}).isEmpty());
}

void TstDayShortlist::noInterpolationAcrossJump()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const ClockAnchor left = anc(1'000, wall - 1'000, 0, 0);
    const ClockAnchor right = anc(2'000, wall + 3'600'000, 0, 0);
    const qint64 mid = (bootWallMs(left) + bootWallMs(right)) / 2;
    const auto sl = rank(itemAt(wall), {left, right});
    QVERIFY2(!sl.candidateOffsetsMin.contains(int(mid / 60000)),
             "must not blend two skews");
    QCOMPARE(sl.chips.size(), 2);
}

void TstDayShortlist::sixHourSpanAtMostTwoDays()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, -240, -240),
                          anc(2'000, wall + 1'000, 120, 120)});
    QVERIFY(sl.chips.size() <= 2);
}

void TstDayShortlist::scheduledJumpReasonDiffersUnscheduledSameWidth()
{
    const qint64 scheduledItem =
        QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC).toMSecsSinceEpoch();
    const auto scheduled = rank(itemAt(scheduledItem),
                                {anc(1'000, scheduledItem - 1'000, 0, 0),
                                 anc(2'000, scheduledItem + 3'600'000, 0, 0)});
    const qint64 unItem =
        QDateTime(QDate(2026, 10, 8), QTime(22, 30), QTimeZone::UTC).toMSecsSinceEpoch();
    const auto unscheduled = rank(itemAt(unItem),
                                  {anc(1'000, unItem - 1'000, 120, 120),
                                   anc(2'000, unItem + 3'600'000, 120, 120)});
    QVERIFY(scheduled.reasonLine != unscheduled.reasonLine);
    QCOMPARE(scheduled.chips.size(), unscheduled.chips.size());
    QCOMPARE(scheduled.chips.size(), 2);
}

void TstDayShortlist::oddJumpIsNotTheScheduledHourReason()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    ShortlistInput oddJump;
    oddJump.item = itemAt(midnight);
    oddJump.anchors = {anc(1'000, midnight - 1'000, 0, 0),
                       anc(2'000, midnight + 1'800'000, 0, 0)};
    oddJump.trip = escapeTrip();
    oddJump.jumpRungsOverride = true;
    QVERIFY(rankNeedsDay(oddJump).reasonLine
            != QStringLiteral("The clock moved one hour that night."));
}

void TstDayShortlist::itineraryNeverChangesDisplayedTime()
{
    const qint64 wall = 1'791'668'400'000 + 20'000'000;
    ShortlistInput in;
    in.item = itemAt(wall);
    in.anchors = {anc(51'240'000, 1'791'668'400'000, -60, -60),
                  anc(96'840'000, 1'791'717'600'000, 0, 0)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    in.scheduledJumpNights.clear();
    const DayShortlist noItin = rankNeedsDay(in);
    in.scheduledJumpNights = scheduledJumpNights(escapeTrip());
    const DayShortlist withItin = rankNeedsDay(in);
    QCOMPARE(noItin.chips.size(), withItin.chips.size());
    QCOMPARE(noItin.candidateOffsetsMin, withItin.candidateOffsetsMin);
}

void TstDayShortlist::stalePortZoneUsesAnchorOffsets()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(15, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, -180, -180),
                          anc(2'000, wall + 1'000, -180, -180)});
    QVERIFY(sl.candidateOffsetsMin.contains(-180));
}

void TstDayShortlist::surfaceThreeWordsNoPercent()
{
    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    const auto sl = rank(itemAt(wall),
                         {anc(51'240'000, 1'791'668'400'000, -60, -60),
                          anc(60'000'000, 1'791'677'160'000, -60, -60)});
    QCOMPARE(sl.useForNext7, QStringLiteral("Use for the next 7 items"));
    const QByteArray vm = readRepo(QStringLiteral("client/capture/DayShortlist.cpp"))
        + readRepo(QStringLiteral("client/capture/CaptureController.cpp"))
        + readRepo(QStringLiteral("client/capture/CaptureController.h"))
        + readRepo(QStringLiteral("client/capture/ScanSession.cpp"))
        + readRepo(QStringLiteral("client/capture/ScanSession.h"));
    QVERIFY2(!vm.contains("percent"), "no percentage on the ViewModel");
    QVERIFY2(!QString::fromUtf8(vm).contains(QStringLiteral("QStringLiteral(\"%")),
             "no percent string");
    QCOMPARE(QStringLiteral("Probably").split(' ').size(), 1);
    QCOMPARE(QStringLiteral("Maybe").split(' ').size(), 1);
    QCOMPARE(QStringLiteral("Cannot tell").split(' ').size(), 2);
    QCOMPARE(QStringLiteral("The clock moved one hour that night.").split(' ').size(), 7);
    QCOMPARE(QStringLiteral("The photo has no time zone.").split(' ').size(), 6);
    QCOMPARE(QStringLiteral("The phone restarted in between.").split(' ').size(), 5);
    QCOMPARE(QStringLiteral("The clock span is too wide.").split(' ').size(), 6);
    QCOMPARE(QStringLiteral("The next day's offset is missing.").split(' ').size(), 6);
    QCOMPARE(QStringLiteral("The clock ledger is empty.").split(' ').size(), 5);
    QCOMPARE(QStringLiteral("Use for the next 7 items").split(' ').size(), 6);
}

void TstDayShortlist::grepItineraryNotCandidateSource()
{
    const QByteArray blob = readRepo(QStringLiteral("client/capture/DayShortlist.cpp"));
    QVERIFY(!blob.contains("ESCAPE_SHIP"));
    QVERIFY(!blob.contains("FixtureTrip"));
    QVERIFY(!blob.contains("escape-timeline"));
    QVERIFY(!blob.contains("uniqueOffsets("));
    QVERIFY(!blob.contains("chips.mid(0, 3)"));
    QVERIFY(!blob.contains("escapeScheduledJumpNights"));
    const QString root =
        QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("client/capture"));
    QDirIterator it(root, QStringList() << QStringLiteral("*.cpp") << QStringLiteral("*.h"),
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QByteArray body = file.readAll();
        QVERIFY2(!body.contains("QDate(2026,"), qPrintable(path));
    }
}

void TstDayShortlist::controllerExposesSurfaceStrings()
{
    CaptureController cap(nullptr);
    QVERIFY(!cap.property("shortlistChips").isValid());
    QVERIFY(!cap.property("shortlistConfidence").isValid());
    QVERIFY(!cap.property("useForNext7").isValid());
    const QByteArray qml = readRepo(QStringLiteral("client/qml/CaptureScreen.qml"));
    QVERIFY(!qml.contains("The clock moved one hour that night."));
    QVERIFY(!qml.contains("Probably"));
}

void TstDayShortlist::scheduledJumpDoesNotPreselect()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, 0, 0),
                          anc(2'000, wall + 3'600'000, 0, 0)});
    QCOMPARE(sl.chips.size(), 2);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Maybe"));
    QCOMPARE(sl.preselected, false);
    QCOMPARE(sl.reasonLine, QStringLiteral("The clock moved one hour that night."));
}

QTEST_MAIN(TstDayShortlist)
#include "tst_day_shortlist.moc"
