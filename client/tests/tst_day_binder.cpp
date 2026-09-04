// Brief 15 PR 9. Step B/C/D day and occasion correlation. Device zone is never read.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTimeZone>

#include <optional>

#include "ITripRepository.h"
#include "capture/DayBinder.h"

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

QDateTime utc(const QDate &d, const QTime &t)
{
    return QDateTime(d, t, QTimeZone::UTC);
}

TripWindow escapeWindow()
{
    TripWindow trip;
    trip.start = QDate(2026, 9, 26);
    trip.end = QDate(2026, 10, 12);
    const QDate first = trip.start.addDays(-1);
    const QDate last = trip.end.addDays(2);
    for (QDate d = first; d <= last; d = d.addDays(1)) {
        BinderDay day;
        day.date = d;
        day.id = QStringLiteral("day_") + d.toString(Qt::ISODate);
        day.shipOffsetMin = -180;
        trip.days.append(day);
    }
    return trip;
}

} // namespace

class TstDayBinder : public QObject
{
    Q_OBJECT

private slots:
    void grepFailsZoneReads();
    void eastbound23hBindsAtBothEnds();
    void missingOffsetDNeedsADay();
    void missingOffsetDPlus1NeedsADay();
    void neverWritesZeroOrUtcForMissingOffset();
    void oneOccasionWindowSuggestsThatOccasion();
    void gapBetweenWindowsSuggestsNeither();
    void outsideEveryWindowKeepsDayOccasionNull();
    void noUnconfirmedOccasionId();
    void twoDaysOutsideWindowDropped();
    void oneDayOutsideEachSideKept();
    void noLocationStillKept();
    void outOfTripLocationStillKept();
    void tripWindowFromAppendsC45ClosingDay();
    void coverageEdges();
};

void TstDayBinder::grepFailsZoneReads()
{
    const QByteArray blob = readRepo(QStringLiteral("client/capture/MediaInstant.cpp"))
        + readRepo(QStringLiteral("client/capture/MediaInstant.h"))
        + readRepo(QStringLiteral("client/capture/DayBinder.cpp"))
        + readRepo(QStringLiteral("client/capture/DayBinder.h"));
    QVERIFY2(!blob.contains("systemTimeZone"), "device zone must not be read");
    QVERIFY2(!blob.contains("currentTimeZone"), "device zone must not be read");
    QVERIFY2(!blob.contains("QTimeZone::system"), "device zone must not be read");
    QVERIFY2(!blob.contains("systemTimeZoneId"), "device zone must not be read");
    QVERIFY2(!blob.contains("QDateTime::currentDateTime()"), "wall local clock must not be read");
    QVERIFY2(!blob.contains("localTime"), "device zone must not be read");
}

void TstDayBinder::eastbound23hBindsAtBothEnds()
{
    TripWindow trip = escapeWindow();
    for (BinderDay &day : trip.days) {
        if (day.date == QDate(2026, 10, 1))
            day.shipOffsetMin = -180;
        else if (day.date == QDate(2026, 10, 2))
            day.shipOffsetMin = -120;
    }
    const BindResult start = bindDay(utc(QDate(2026, 10, 1), QTime(3, 0, 0)), trip);
    QCOMPARE(start.dayDate, QStringLiteral("2026-10-01"));
    QVERIFY(!start.needsDay);
    QVERIFY(start.inWindow);

    const BindResult last = bindDay(utc(QDate(2026, 10, 2), QTime(1, 59, 59)), trip);
    QCOMPARE(last.dayDate, QStringLiteral("2026-10-01"));

    const BindResult next = bindDay(utc(QDate(2026, 10, 2), QTime(2, 0, 0)), trip);
    QCOMPARE(next.dayDate, QStringLiteral("2026-10-02"));
}

void TstDayBinder::missingOffsetDNeedsADay()
{
    TripWindow trip = escapeWindow();
    for (BinderDay &day : trip.days) {
        if (day.date == QDate(2026, 10, 1))
            day.shipOffsetMin.reset();
    }
    const BindResult r = bindDay(utc(QDate(2026, 10, 1), QTime(12, 0, 0)), trip);
    QVERIFY(r.needsDay);
    QVERIFY(r.dayDate.isEmpty());
    QVERIFY(!r.shipOffsetMin.has_value());
    QCOMPARE(r.occasionChips.size(), 0);
}

void TstDayBinder::missingOffsetDPlus1NeedsADay()
{
    TripWindow trip = escapeWindow();
    for (BinderDay &day : trip.days) {
        if (day.date == QDate(2026, 10, 2))
            day.shipOffsetMin.reset();
    }
    const BindResult r = bindDay(utc(QDate(2026, 10, 1), QTime(12, 0, 0)), trip);
    QVERIFY(r.needsDay);
    QVERIFY(r.dayDate.isEmpty());
    QVERIFY(!r.shipOffsetMin.has_value());
}

void TstDayBinder::neverWritesZeroOrUtcForMissingOffset()
{
    TripWindow trip = escapeWindow();
    for (BinderDay &day : trip.days)
        day.shipOffsetMin.reset();
    const BindResult r = bindDay(utc(QDate(2026, 9, 28), QTime(17, 0, 0)), trip);
    QVERIFY(r.needsDay);
    QVERIFY(!r.shipOffsetMin.has_value());
    QVERIFY(r.dayDate != QStringLiteral("1970-01-01"));
}

void TstDayBinder::oneOccasionWindowSuggestsThatOccasion()
{
    TripWindow trip = escapeWindow();
    BinderOccasion occ;
    occ.id = QStringLiteral("ashore");
    occ.day = QDate(2026, 9, 28);
    occ.start = QStringLiteral("09:00");
    occ.end = QStringLiteral("16:00");
    trip.occasions.append(occ);
    const BindResult r = bindDay(utc(QDate(2026, 9, 28), QTime(15, 30, 0)), trip);
    QCOMPARE(r.dayDate, QStringLiteral("2026-09-28"));
    QCOMPARE(r.occasionChips, QStringList{QStringLiteral("ashore")});
    QVERIFY(r.occasionId.isEmpty());
}

void TstDayBinder::gapBetweenWindowsSuggestsNeither()
{
    TripWindow trip = escapeWindow();
    BinderOccasion a;
    a.id = QStringLiteral("breakfast");
    a.day = QDate(2026, 9, 28);
    a.start = QStringLiteral("08:00");
    a.end = QStringLiteral("09:00");
    BinderOccasion b;
    b.id = QStringLiteral("dinner");
    b.day = QDate(2026, 9, 28);
    b.start = QStringLiteral("18:00");
    b.end = QStringLiteral("20:00");
    trip.occasions << a << b;
    const BindResult r = bindDay(utc(QDate(2026, 9, 28), QTime(15, 0, 0)), trip);
    QCOMPARE(r.dayDate, QStringLiteral("2026-09-28"));
    QCOMPARE(r.occasionChips.size(), 2);
    QVERIFY(r.occasionId.isEmpty());
}

void TstDayBinder::outsideEveryWindowKeepsDayOccasionNull()
{
    TripWindow trip = escapeWindow();
    BinderOccasion occ;
    occ.id = QStringLiteral("ashore");
    occ.day = QDate(2026, 9, 28);
    occ.start = QStringLiteral("09:00");
    occ.end = QStringLiteral("16:00");
    trip.occasions.append(occ);
    const BindResult r = bindDay(utc(QDate(2026, 9, 28), QTime(23, 0, 0)), trip);
    QCOMPARE(r.dayDate, QStringLiteral("2026-09-28"));
    QVERIFY(r.occasionChips.isEmpty());
    QVERIFY(r.occasionId.isEmpty());
}

void TstDayBinder::noUnconfirmedOccasionId()
{
    const QByteArray src = readRepo(QStringLiteral("client/capture/DayBinder.cpp"));
    QVERIFY2(!src.contains("occasionId ="), "no unconfirmed occasion_id write");
    QVERIFY2(!src.contains("occasion_id"), "no unconfirmed occasion_id write");
}

void TstDayBinder::twoDaysOutsideWindowDropped()
{
    const TripWindow trip = escapeWindow();
    const BindResult early = bindDay(utc(QDate(2026, 9, 24), QTime(12, 0, 0)), trip);
    QVERIFY(!early.inWindow);
    const BindResult late = bindDay(utc(QDate(2026, 10, 14), QTime(12, 0, 0)), trip);
    QVERIFY(!late.inWindow);
}

void TstDayBinder::oneDayOutsideEachSideKept()
{
    const TripWindow trip = escapeWindow();
    const BindResult before = bindDay(utc(QDate(2026, 9, 25), QTime(15, 0, 0)), trip);
    QVERIFY(before.inWindow);
    const BindResult after = bindDay(utc(QDate(2026, 10, 13), QTime(15, 0, 0)), trip);
    QVERIFY(after.inWindow);
}

void TstDayBinder::noLocationStillKept()
{
    const BindResult r = bindDay(utc(QDate(2026, 9, 28), QTime(15, 0, 0)), escapeWindow());
    QVERIFY(r.inWindow);
}

void TstDayBinder::outOfTripLocationStillKept()
{
    CaptureCoords home;
    home.lat = 40.7;
    home.lon = -74.0;
    const BindResult r =
        bindDay(utc(QDate(2026, 9, 28), QTime(15, 0, 0)), escapeWindow(), home);
    QVERIFY(r.inWindow);
}

void TstDayBinder::tripWindowFromAppendsC45ClosingDay()
{
    QVERIFY(tripWindowFrom({}).days.isEmpty());

    QVector<DayRow> days;
    for (QDate d(2026, 9, 26); d <= QDate(2026, 10, 12); d = d.addDays(1)) {
        DayRow row;
        row.date = d;
        row.id = QStringLiteral("day_") + d.toString(Qt::ISODate);
        row.segmentTimeOffsetMin = 120;
        days.append(row);
    }
    QCOMPARE(days.size(), 17);
    for (const DayRow &row : days)
        QVERIFY(row.date != QDate(2026, 10, 13));

    const TripWindow window = tripWindowFrom(days);
    QCOMPARE(window.start, QDate(2026, 9, 26));
    QCOMPARE(window.end, QDate(2026, 10, 12));
    QCOMPARE(window.days.size(), 18);
    QCOMPARE(window.days.last().date, QDate(2026, 10, 13));
    QCOMPARE(window.days.last().shipOffsetMin, std::optional<int>{120});
    QCOMPARE(window.days.last().id, QString());

    const BindResult r = bindDay(utc(QDate(2026, 10, 12), QTime(10, 0, 0)), window);
    QCOMPARE(r.dayDate, QStringLiteral("2026-10-12"));
    QVERIFY(!r.needsDay);
    QVERIFY(r.inWindow);

    DayRow already;
    already.date = QDate(2026, 10, 13);
    already.id = QStringLiteral("kept");
    already.segmentTimeOffsetMin = 90;
    QVector<DayRow> withClose = days;
    withClose.insert(0, already);
    const TripWindow present = tripWindowFrom(withClose);
    QCOMPARE(present.days.size(), 18);
    int closes = 0;
    QString closeId;
    for (const BinderDay &day : present.days) {
        if (day.date != QDate(2026, 10, 13))
            continue;
        ++closes;
        closeId = day.id;
    }
    QCOMPARE(closes, 1);
    QCOMPARE(closeId, QStringLiteral("kept"));

    const QByteArray today = readRepo(QStringLiteral("features/today/TodayViewModel.cpp"));
    QVERIFY2(today.contains("tripWindowFrom(m_repo->days())"),
             "notifyAll calls tripWindowFrom(m_repo->days())");
    QVERIFY2(today.contains("CaptureController::instance()->setTripWindow"),
             "notifyAll calls CaptureController::setTripWindow");
}

void TstDayBinder::coverageEdges()
{
    BindResult empty = bindDay(QDateTime(), TripWindow());
    QVERIFY(!empty.inWindow);
    QVERIFY(empty.needsDay);
    TripWindow trip = escapeWindow();
    BinderOccasion a;
    a.id = QStringLiteral("here");
    a.day = QDate(2026, 9, 28);
    a.start = QStringLiteral("08:00");
    a.end = QStringLiteral("09:00");
    a.place = CaptureCoords{44.65, -63.57};
    BinderOccasion b;
    b.id = QStringLiteral("there");
    b.day = QDate(2026, 9, 28);
    b.start = QStringLiteral("18:00");
    b.end = QStringLiteral("20:00");
    b.place = CaptureCoords{10.0, 10.0};
    trip.occasions << a << b;
    const BindResult r =
        bindDay(utc(QDate(2026, 9, 28), QTime(15, 0, 0)), trip, CaptureCoords{44.65, -63.57});
    QCOMPARE(r.occasionChips.size(), 1);
    QCOMPARE(r.occasionChips.at(0), QStringLiteral("here"));

    BinderOccasion overlap = a;
    overlap.id = QStringLiteral("also");
    overlap.start = QStringLiteral("08:00");
    overlap.end = QStringLiteral("12:00");
    BinderOccasion bad = a;
    bad.id = QStringLiteral("bad");
    bad.start = QStringLiteral("xx");
    bad.end = QStringLiteral("yy");
    trip.occasions << overlap << bad;
    const BindResult two =
        bindDay(utc(QDate(2026, 9, 28), QTime(11, 0, 0)), trip, std::nullopt);
    QVERIFY(two.occasionChips.size() >= 1);

    BinderOccasion noPlace;
    noPlace.id = QStringLiteral("np");
    noPlace.day = QDate(2026, 9, 28);
    noPlace.start = QStringLiteral("00:00");
    noPlace.end = QStringLiteral("01:00");
    trip.occasions << noPlace;
    const BindResult gap =
        bindDay(utc(QDate(2026, 9, 28), QTime(15, 0, 0)), trip, CaptureCoords{0, 0});
    QVERIFY(gap.occasionChips.size() >= 1);

    TripWindow none;
    none.start = QDate();
    none.end = QDate();
    BinderDay lone;
    lone.date = QDate(2026, 9, 28);
    lone.id = QStringLiteral("lone");
    lone.shipOffsetMin = 0;
    none.days.append(lone);
    QVERIFY(!bindDay(utc(QDate(2026, 9, 28), QTime(12, 0, 0)), none).inWindow);
}

QTEST_MAIN(TstDayBinder)
#include "tst_day_binder.moc"
