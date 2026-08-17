// DayBinder: eastbound day, missing offsets, occasion chips.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QTimeZone>

#include "DayBinder.h"

class TstDayBinder : public QObject
{
    Q_OBJECT

private slots:
    void eastbound23hBindsAtBothEnds();
    void missingOffsetDNeedsDay();
    void missingOffsetD1NeedsDay();
    void oneOccasionSuggestsOne();
    void gapOffersTwoChipsWritesNoOccasion();
    void outsideWindowsKeepsDayNullOccasion();
    void widenedWindowKeepsOneDayEachSide();
    void twoDaysOutsideDropped();
    void invalidUtcNeedsDay();
    void gpsBreaksOccasionGap();
};

namespace {

QDateTime utcAt(int y, int mo, int d, int h, int mi, int s = 0)
{
    return QDateTime(QDate(y, mo, d), QTime(h, mi, s), QTimeZone::UTC);
}

DayOffset off(const char *date, int min, bool has = true)
{
    DayOffset d;
    d.date = QString::fromLatin1(date);
    d.dayId = d.date;
    d.offsetMin = min;
    d.hasOffset = has;
    return d;
}

} // namespace

void TstDayBinder::eastbound23hBindsAtBothEnds()
{
    BindInput in;
    in.days = {off("2026-10-03", 120), off("2026-10-04", 180)};
    in.utc = utcAt(2026, 10, 2, 22, 0, 0);
    BindResult a = bindDay(in);
    QCOMPARE(a.dayDate, QStringLiteral("2026-10-03"));
    QVERIFY(!a.needsDay);

    in.utc = utcAt(2026, 10, 3, 20, 59, 59);
    BindResult b = bindDay(in);
    QCOMPARE(b.dayDate, QStringLiteral("2026-10-03"));
    QVERIFY(!b.needsDay);
}

void TstDayBinder::missingOffsetDNeedsDay()
{
    BindInput in;
    in.days = {off("2026-09-27", 0, false), off("2026-09-28", 0)};
    in.utc = utcAt(2026, 9, 27, 12, 0);
    const BindResult r = bindDay(in);
    QVERIFY(r.needsDay);
    QVERIFY(r.dayDate.isEmpty());
    QCOMPARE(r.label, QStringLiteral("Needs a day"));
    QVERIFY(r.occasionId.isEmpty());
    QCOMPARE(r.offsetMin, 0);
}

void TstDayBinder::missingOffsetD1NeedsDay()
{
    BindInput in;
    in.days = {off("2026-09-27", -180), off("2026-09-28", 0, false)};
    in.utc = utcAt(2026, 9, 27, 12, 0);
    const BindResult r = bindDay(in);
    QVERIFY(r.needsDay);
    QCOMPARE(r.label, QStringLiteral("Needs a day"));
    QVERIFY(r.dayDate.isEmpty());
}

void TstDayBinder::oneOccasionSuggestsOne()
{
    BindInput in;
    in.days = {off("2026-09-27", 0), off("2026-09-28", 0)};
    in.utc = utcAt(2026, 9, 27, 10, 30);
    OccasionWindow w;
    w.id = QStringLiteral("brunch");
    w.chip = QStringLiteral("Brunch");
    w.startMin = 10 * 60;
    w.endMin = 12 * 60;
    in.occasions = {w};
    const BindResult r = bindDay(in);
    QCOMPARE(r.dayDate, QStringLiteral("2026-09-27"));
    QCOMPARE(r.occasionChips, QVector<QString>{QStringLiteral("Brunch")});
    QVERIFY(r.occasionId.isEmpty());
}

void TstDayBinder::gapOffersTwoChipsWritesNoOccasion()
{
    BindInput in;
    in.days = {off("2026-09-27", 0), off("2026-09-28", 0)};
    in.utc = utcAt(2026, 9, 27, 13, 0);
    OccasionWindow a;
    a.id = QStringLiteral("a");
    a.chip = QStringLiteral("Morning");
    a.startMin = 8 * 60;
    a.endMin = 11 * 60;
    OccasionWindow b;
    b.id = QStringLiteral("b");
    b.chip = QStringLiteral("Dinner");
    b.startMin = 18 * 60;
    b.endMin = 21 * 60;
    in.occasions = {a, b};
    const BindResult r = bindDay(in);
    QCOMPARE(r.occasionChips.size(), 2);
    QVERIFY(r.occasionChips.contains(QStringLiteral("Morning")));
    QVERIFY(r.occasionChips.contains(QStringLiteral("Dinner")));
    QVERIFY(r.occasionId.isEmpty());
}

void TstDayBinder::outsideWindowsKeepsDayNullOccasion()
{
    BindInput in;
    in.days = {off("2026-09-27", 0), off("2026-09-28", 0)};
    in.utc = utcAt(2026, 9, 27, 23, 0);
    OccasionWindow w;
    w.id = QStringLiteral("x");
    w.chip = QStringLiteral("Port");
    w.startMin = 9 * 60;
    w.endMin = 12 * 60;
    in.occasions = {w};
    const BindResult r = bindDay(in);
    QCOMPARE(r.dayDate, QStringLiteral("2026-09-27"));
    QVERIFY(r.occasionChips.isEmpty());
    QVERIFY(r.occasionId.isEmpty());
    QVERIFY(!r.needsDay);
}

void TstDayBinder::widenedWindowKeepsOneDayEachSide()
{
    TripWindow w;
    QVERIFY(inWidenedWindow(utcAt(2026, 9, 26, 12, 0), w));
    QVERIFY(inWidenedWindow(utcAt(2026, 10, 12, 12, 0), w));
    QVERIFY(inWidenedWindow(utcAt(2026, 9, 25, 12, 0), w));
    QVERIFY(inWidenedWindow(utcAt(2026, 10, 13, 12, 0), w));
}

void TstDayBinder::twoDaysOutsideDropped()
{
    TripWindow w;
    QVERIFY(!inWidenedWindow(utcAt(2026, 9, 24, 12, 0), w));
    QVERIFY(!inWidenedWindow(utcAt(2026, 10, 14, 12, 0), w));
    QVERIFY(!inWidenedWindow({}, w));
}

void TstDayBinder::invalidUtcNeedsDay()
{
    BindInput in;
    const BindResult r = bindDay(in);
    QVERIFY(r.needsDay);
    QCOMPARE(r.label, QStringLiteral("Needs a day"));
    BindInput junk;
    junk.utc = utcAt(2026, 9, 27, 12, 0);
    junk.days = {off("not-a-date", 0)};
    QVERIFY(bindDay(junk).needsDay);
}

void TstDayBinder::gpsBreaksOccasionGap()
{
    BindInput in;
    in.days = {off("2026-09-27", 0), off("2026-09-28", 0)};
    in.utc = utcAt(2026, 9, 27, 13, 0);
    in.hasFix = true;
    in.lat = 44.65;
    in.lon = -63.57;
    OccasionWindow a;
    a.id = QStringLiteral("a");
    a.chip = QStringLiteral("Morning");
    a.startMin = 8 * 60;
    a.endMin = 11 * 60;
    a.hasPlace = true;
    a.lat = 44.65;
    a.lon = -63.57;
    OccasionWindow b;
    b.id = QStringLiteral("b");
    b.chip = QStringLiteral("Dinner");
    b.startMin = 18 * 60;
    b.endMin = 21 * 60;
    b.hasPlace = true;
    b.lat = 40.0;
    b.lon = -74.0;
    in.occasions = {a, b};
    const BindResult r = bindDay(in);
    QCOMPARE(r.occasionChips, QVector<QString>{QStringLiteral("Morning")});
    QVERIFY(r.occasionId.isEmpty());

    in.lat = 40.0;
    in.lon = -74.0;
    const BindResult dinner = bindDay(in);
    QCOMPARE(dinner.occasionChips, QVector<QString>{QStringLiteral("Dinner")});

    in.lat = 10.0;
    in.lon = 10.0;
    const BindResult both = bindDay(in);
    QCOMPARE(both.occasionChips.size(), 2);
}

QTEST_MAIN(TstDayBinder)
#include "tst_day_binder.moc"
