// TP-15 / TP-16. Traveler day events are trip Scope A only; empty days stay empty.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QTemporaryDir>

#include "DayEventStore.h"
#include "TodayViewModel.h"
#include "fake/FakeTripRepository.h"

class TstDayEvents : public QObject
{
    Q_OBJECT

private slots:
    void emptyDayStaysEmptyUntilAdd();
    void scopeAOnlyRefusesOtherScopes();
    void addEventMergesIntoDiary();
    void toOccasionMapsClockAndScope();
    void forDateFiltersByTripAndSorts();
    void persistenceRoundTripAndRemove();
    void saveRejectsInvalidRows();
    void invalidStartTimeKeepsRawClock();
    void updateExistingEvent();
    void jsonRoundTripWithDefaults();
};

void TstDayEvents::emptyDayStaysEmptyUntilAdd()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    DayEventStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("events.json")));
    store.clear();

    FakeTripRepository repo;
    DayRow day;
    day.date = QDate(2026, 9, 28);
    day.dayNumber = 3;
    day.kind = QStringLiteral("port");
    repo.setDayRows({day});
    TripData visible;
    visible.dayNumber = 3;
    visible.date = day.date;
    repo.setVisible(visible);
    repo.setOccasionRows({});

    TodayViewModel today(nullptr);
    today.setTripRepository(&repo);
    today.setDayEventStore(&store);
    QCOMPARE(today.occasions()->rowCount(), 0);

    const QString id = today.addEvent(QStringLiteral("11:00"), QStringLiteral("Coffee"),
                                      QStringLiteral("pier cafe"));
    QVERIFY(!id.isEmpty());
    QCOMPARE(today.occasions()->rowCount(), 1);
    QCOMPARE(store.events().first().scope, QStringLiteral("Trip"));
}

void TstDayEvents::scopeAOnlyRefusesOtherScopes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    DayEventStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("events.json")));
    store.clear();

    DayEventEntry bad;
    bad.id = QStringLiteral("x");
    bad.tripId = QStringLiteral("t");
    bad.date = QDate(2026, 9, 28);
    bad.start = QStringLiteral("10:00");
    bad.name = QStringLiteral("Private");
    bad.scope = QStringLiteral("Kelby");
    store.saveEvent(bad);
    QCOMPARE(store.events().size(), 0);
}

void TstDayEvents::addEventMergesIntoDiary()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    DayEventStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("events.json")));
    store.clear();

    FakeTripRepository repo;
    DayRow day;
    day.date = QDate(2026, 9, 28);
    day.dayNumber = 3;
    repo.setDayRows({day});
    TripData visible;
    visible.date = day.date;
    visible.dayNumber = 3;
    repo.setVisible(visible);

    Occasion seeded;
    seeded.id = QStringLiteral("seed");
    seeded.start = QStringLiteral("08:00");
    seeded.time = QStringLiteral("8:00 AM");
    seeded.name = QStringLiteral("Breakfast");
    repo.setOccasionRows({seeded});

    TodayViewModel today(nullptr);
    today.setTripRepository(&repo);
    today.setDayEventStore(&store);
    today.addEvent(QStringLiteral("15:00"), QStringLiteral("Walk"), QString());
    QCOMPARE(today.occasions()->rowCount(), 2);
}

void TstDayEvents::toOccasionMapsClockAndScope()
{
    DayEventEntry entry;
    entry.id = QStringLiteral("evt1");
    entry.date = QDate(2026, 9, 28);
    entry.start = QStringLiteral("11:30");
    entry.name = QStringLiteral("Lunch");
    entry.note = QStringLiteral("Deck 8");
    entry.scope = QStringLiteral("Trip");

    const Occasion o = entry.toOccasion();
    QCOMPARE(o.name, QStringLiteral("Lunch"));
    QCOMPARE(o.eyebrow, QStringLiteral("Trip"));
    QCOMPARE(o.time, QStringLiteral("11:30 AM"));
    QCOMPARE(o.dayId, QStringLiteral("2026-09-28"));
}

void TstDayEvents::forDateFiltersByTripAndSorts()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    DayEventStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("events.json")));
    store.clear();

    DayEventEntry early;
    early.id = QStringLiteral("a");
    early.tripId = QStringLiteral("trip-a");
    early.date = QDate(2026, 9, 28);
    early.start = QStringLiteral("09:00");
    early.name = QStringLiteral("Early");
    store.saveEvent(early);

    DayEventEntry late;
    late.id = QStringLiteral("b");
    late.tripId = QStringLiteral("trip-a");
    late.date = QDate(2026, 9, 28);
    late.start = QStringLiteral("15:00");
    late.name = QStringLiteral("Late");
    store.saveEvent(late);

    DayEventEntry otherTrip;
    otherTrip.id = QStringLiteral("c");
    otherTrip.tripId = QStringLiteral("trip-b");
    otherTrip.date = QDate(2026, 9, 28);
    otherTrip.start = QStringLiteral("12:00");
    otherTrip.name = QStringLiteral("Other");
    store.saveEvent(otherTrip);

    const QVector<DayEventEntry> rows = store.forDate(QDate(2026, 9, 28), QStringLiteral("trip-a"));
    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows.first().id, QStringLiteral("a"));
    QCOMPARE(rows.last().id, QStringLiteral("b"));
}

void TstDayEvents::persistenceRoundTripAndRemove()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("events.json"));

    DayEventStore writer;
    writer.setStoragePath(path);
    writer.clear();

    DayEventEntry entry;
    entry.id = QStringLiteral("persist");
    entry.tripId = QStringLiteral("escape-2026");
    entry.date = QDate(2026, 9, 28);
    entry.start = QStringLiteral("10:00");
    entry.name = QStringLiteral("Tour");
    entry.detail = QStringLiteral("Old town");
    writer.saveEvent(entry);

    DayEventStore reader;
    reader.setStoragePath(path);
    QCOMPARE(reader.events().size(), 1);
    QCOMPARE(reader.events().first().detail, QStringLiteral("Old town"));

    writer.removeEvent(QStringLiteral("persist"));
    QCOMPARE(writer.events().size(), 0);

    DayEventStore reread;
    reread.setStoragePath(path);
    QCOMPARE(reread.events().size(), 0);
}

void TstDayEvents::saveRejectsInvalidRows()
{
    DayEventStore store;
    store.clear();

    DayEventEntry blankName;
    blankName.id = QStringLiteral("x");
    blankName.date = QDate(2026, 9, 28);
    blankName.name = QStringLiteral("   ");
    store.saveEvent(blankName);
    QCOMPARE(store.events().size(), 0);

    DayEventEntry badDate;
    badDate.id = QStringLiteral("y");
    badDate.name = QStringLiteral("No date");
    store.saveEvent(badDate);
    QCOMPARE(store.events().size(), 0);
}

void TstDayEvents::invalidStartTimeKeepsRawClock()
{
    DayEventEntry entry;
    entry.id = QStringLiteral("bad-clock");
    entry.date = QDate(2026, 9, 28);
    entry.start = QStringLiteral("soon");
    entry.name = QStringLiteral("Meet");
    entry.scope = QStringLiteral("Trip");

    const Occasion o = entry.toOccasion();
    QCOMPARE(o.clock, QStringLiteral("soon"));
    QCOMPARE(o.time, QStringLiteral("soon"));
    QVERIFY(o.meridiem.isEmpty());
}

void TstDayEvents::updateExistingEvent()
{
    DayEventStore store;
    store.clear();

    DayEventEntry entry;
    entry.id = QStringLiteral("update-me");
    entry.tripId = QStringLiteral("escape-2026");
    entry.date = QDate(2026, 9, 28);
    entry.start = QStringLiteral("10:00");
    entry.name = QStringLiteral("Tour");
    store.saveEvent(entry);

    entry.detail = QStringLiteral("Old town");
    store.saveEvent(entry);
    QCOMPARE(store.events().size(), 1);
    QCOMPARE(store.events().first().detail, QStringLiteral("Old town"));
}

void TstDayEvents::jsonRoundTripWithDefaults()
{
    DayEventEntry original;
    original.id = QStringLiteral("json-evt");
    original.tripId = QStringLiteral("escape-2026");
    original.date = QDate(2026, 9, 28);
    original.start = QStringLiteral("14:30");
    original.name = QStringLiteral("Snack");
    original.note = QStringLiteral("Deck");
    original.detail = QStringLiteral("Deck 8");

    const DayEventEntry parsed = DayEventEntry::fromJson(original.toJson());
    QCOMPARE(parsed.scope, QStringLiteral("Trip"));
    QCOMPARE(parsed.kind, QStringLiteral("other"));
    QCOMPARE(parsed.detail, QStringLiteral("Deck 8"));
}

QTEST_MAIN(TstDayEvents)
#include "tst_day_events.moc"
