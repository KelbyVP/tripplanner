// Brief 15 PR 10. Library neighbours, GPS session, confirmation.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTimeZone>

#include "capture/DayShortlist.h"
#include "support/RepoBytes.h"
#include "support/DayShortlistFixture.h"

namespace {

using tptest::escapeTrip;
using tptest::anc;
using tptest::itemAt;

using tptest::readRepo;

} // namespace

class TstDayShortlistEvidence : public QObject
{
    Q_OBJECT

private slots:
    void libraryNeighboursSameDayZeroAnchors();
    void libraryNeighboursDifferentDaysIntersection();
    void generationAddedBeatsDateField();
    void secondDeviceDisablesLibraryOrder();
    void notCameraWrittenDisablesLibraryOrder();
    void oneLibraryNeighbourDoesNotSettle();
    void rightOnlyLibraryNeighbourDoesNotSettle();
    void libraryDifferentDirectoriesDoNotSettle();
    void librarySameDayIsNotR0();
    void libraryNeighbourOrderFollowsDatesNotGeneration();
    void gpsPhotoSettlesSession();
    void gpsSkewPinsSiblingWrongNaiveUtc();
    void zeroGpsUtcStillRanks();
    void liveGpsWallDistinctFromUtc();
    void confirmationReranks();
    void unknownConfirmationKeepsBothChips();
};

void TstDayShortlistEvidence::libraryNeighboursSameDayZeroAnchors()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.dayId = QStringLiteral("day_2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    left.placed = true;
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
    QCOMPARE(sl.anchorsRead, false);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Probably"));
}

void TstDayShortlistEvidence::libraryNeighboursDifferentDaysIntersection()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    NeighbourDay right = left;
    right.generationAdded = 90;
    right.dayDate = QStringLiteral("2026-09-29");
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 2);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
    QCOMPARE(sl.chips.at(1).dayDate, QStringLiteral("2026-09-29"));
}

void TstDayShortlistEvidence::generationAddedBeatsDateField()
{
    NeedsDayItem item = itemAt(
        QDateTime(QDate(2026, 10, 9), QTime(12, 0), QTimeZone::UTC).toMSecsSinceEpoch());
    item.generationAdded = 50;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    left.dateFieldMs = QDateTime(QDate(2026, 10, 8), QTime(12, 0), QTimeZone::UTC)
                           .toMSecsSinceEpoch();
    NeighbourDay right = left;
    right.generationAdded = 90;
    right.dateFieldMs = QDateTime(QDate(2026, 10, 10), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
    QCOMPARE(sl.anchorsRead, false);
}

void TstDayShortlistEvidence::secondDeviceDisablesLibraryOrder()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.anchors = {anc(1'000, 1'791'668'400'000, -180, -180),
                  anc(2'000, 1'791'677'160'000, -180, -180)};
    in.item.wallMs = 1'791'668'400'000 + 3'600'000;
    in.item.utcMs = in.item.wallMs;
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = QStringLiteral("other");
    left.cameraWritten = true;
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.anchorsRead, true);
}

void TstDayShortlistEvidence::notCameraWrittenDisablesLibraryOrder()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    item.cameraWritten = false;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.item.wallMs = 1'791'668'400'000 + 3'600'000;
    in.item.utcMs = in.item.wallMs;
    in.anchors = {anc(1'000, 1'791'668'400'000, -180, -180),
                  anc(2'000, 1'791'677'160'000, -180, -180)};
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.anchorsRead, true);
}

void TstDayShortlistEvidence::oneLibraryNeighbourDoesNotSettle()
{
    ShortlistInput in;
    in.item = itemAt(1);
    in.trip = escapeTrip();
    NeighbourDay only;
    only.generationAdded = 10;
    only.dayDate = QStringLiteral("2026-09-28");
    only.deviceLocalId = in.item.deviceLocalId;
    only.cameraWritten = true;
    in.neighbours = {only};
    QVERIFY(rankNeedsDay(in).chips.isEmpty());
}

void TstDayShortlistEvidence::rightOnlyLibraryNeighbourDoesNotSettle()
{
    NeighbourDay rightOnly;
    rightOnly.generationAdded = 90;
    rightOnly.dayDate = QStringLiteral("2026-09-28");
    rightOnly.deviceLocalId = QStringLiteral("dev-a");
    rightOnly.cameraWritten = true;
    ShortlistInput rOnly;
    rOnly.item = itemAt(1);
    rOnly.item.generationAdded = 50;
    rOnly.neighbours = {rightOnly};
    rOnly.trip = escapeTrip();
    QVERIFY(rankNeedsDay(rOnly).chips.isEmpty());
}

void TstDayShortlistEvidence::libraryDifferentDirectoriesDoNotSettle()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    item.directory = QStringLiteral("Camera");
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    left.placed = true;
    left.directory = QStringLiteral("Downloads");
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.anchorsRead, false);
    QCOMPARE(sl.chips.size(), 0);
}

void TstDayShortlistEvidence::librarySameDayIsNotR0()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    item.directory = QStringLiteral("Camera");
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    left.placed = true;
    left.directory = QStringLiteral("Camera");
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 1);
    QVERIFY(sl.rung != QStringLiteral("R0"));
    QCOMPARE(sl.estimateMarker, false);
    QCOMPARE(sl.anchorsRead, false);
}

void TstDayShortlistEvidence::libraryNeighbourOrderFollowsDatesNotGeneration()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    item.directory = QStringLiteral("Camera");
    NeighbourDay laterLeft;
    laterLeft.generationAdded = 10;
    laterLeft.dayDate = QStringLiteral("2026-09-29");
    laterLeft.deviceLocalId = item.deviceLocalId;
    laterLeft.cameraWritten = true;
    laterLeft.placed = true;
    laterLeft.directory = QStringLiteral("Camera");
    NeighbourDay earlierRight = laterLeft;
    earlierRight.generationAdded = 90;
    earlierRight.dayDate = QStringLiteral("2026-09-28");
    ShortlistInput swappedLib;
    swappedLib.item = item;
    swappedLib.trip = escapeTrip();
    swappedLib.neighbours = {laterLeft, earlierRight};
    QCOMPARE(rankNeedsDay(swappedLib).chips.size(), 2);
    QCOMPARE(rankNeedsDay(swappedLib).chips.at(0).dayDate, QStringLiteral("2026-09-28"));
}

void TstDayShortlistEvidence::gpsPhotoSettlesSession()
{
    const qint64 wall = QDateTime(QDate(2026, 9, 28), QTime(15, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    NeedsDayItem gps = itemAt(wall, true);
    gps.hasGps = true;
    gps.gpsUtcMs = wall;
    gps.id = QStringLiteral("gps");
    NeedsDayItem other = itemAt(wall + 60'000);
    other.id = QStringLiteral("other");
    ShortlistInput in;
    in.item = other;
    in.sessionItems = {gps, other};
    in.trip = escapeTrip();
    in.anchors = {anc(1'000, wall - 60'000, -180, -180, QStringLiteral("boot-a"),
                      QStringLiteral("none"))};
    in.jumpRungsOverride = true;
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
}

void TstDayShortlistEvidence::gpsSkewPinsSiblingWrongNaiveUtc()
{
    const qint64 naive = QDateTime(QDate(2026, 10, 2), QTime(23, 30), QTimeZone::UTC)
                             .toMSecsSinceEpoch();
    const qint64 gpsUtc = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                              .toMSecsSinceEpoch();
    NeedsDayItem gps = itemAt(naive);
    gps.hasGps = true;
    gps.gpsUtcMs = gpsUtc;
    gps.wallMs = naive;
    gps.utcMs = naive;
    gps.id = QStringLiteral("gps");
    NeedsDayItem sibling = itemAt(naive);
    sibling.id = QStringLiteral("sib");
    sibling.selfDating = false;
    ShortlistInput in;
    in.item = sibling;
    in.sessionItems = {gps};
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-10-03"));
}

void TstDayShortlistEvidence::zeroGpsUtcStillRanks()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    NeedsDayItem gps0 = itemAt(midnight);
    gps0.hasGps = true;
    gps0.gpsUtcMs = 0;
    ShortlistInput g;
    g.item = gps0;
    g.sessionItems = {gps0};
    g.trip = escapeTrip();
    QVERIFY(!rankNeedsDay(g).rung.isEmpty());
}

void TstDayShortlistEvidence::liveGpsWallDistinctFromUtc()
{
    const qint64 gps = 1'000;
    QCOMPARE(gpsSessionWallMs(gps, 2'000, 0, false), qint64(2'000));
    QCOMPARE(gpsSessionWallMs(gps, gps, 3'000, true), qint64(3'000));
    QCOMPARE(gpsSessionWallMs(gps, 0, 0, false), gps);
    const QByteArray cap = readRepo(QStringLiteral("client/capture/ScanSession.cpp"));
    QVERIFY2(cap.contains("gpsSessionWallMs"), "live scan must keep GPS UTC distinct from wall");
}

void TstDayShortlistEvidence::confirmationReranks()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    ShortlistInput in;
    in.item = itemAt(wall);
    in.anchors = {anc(1'000, wall - 1'000, 0, 0),
                  anc(2'000, wall + 3'600'000, 0, 0)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    in.scheduledJumpNights = scheduledJumpNights(escapeTrip());
    const DayShortlist before = rankNeedsDay(in);
    QVERIFY(before.chips.size() >= 2);
    in.confirmedDay = before.chips.at(1).dayDate;
    const DayShortlist after = rankNeedsDay(in);
    QCOMPARE(after.chips.at(0).dayDate, in.confirmedDay);
}

void TstDayShortlistEvidence::unknownConfirmationKeepsBothChips()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    ShortlistInput eqW;
    eqW.item = itemAt(midnight);
    eqW.anchors = {anc(1'000, midnight - 1'000, 0, 0),
                   anc(2'000, midnight + 3'600'000, 0, 0)};
    eqW.trip = escapeTrip();
    eqW.jumpRungsOverride = true;
    eqW.confirmedDay = QStringLiteral("2099-01-01");
    QCOMPARE(rankNeedsDay(eqW).chips.size(), 2);
}

QTEST_MAIN(TstDayShortlistEvidence)
#include "tst_day_shortlist_evidence.moc"
