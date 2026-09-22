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

QTEST_MAIN(TstDayEvents)
#include "tst_day_events.moc"
