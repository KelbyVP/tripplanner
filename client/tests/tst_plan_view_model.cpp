#include "PlanViewModel.h"
#include "SegmentCatalogStore.h"
#include "fake/FakeTripRepository.h"

#include <QtTest>
#include <QDate>
#include <QSignalSpy>
#include <QTemporaryDir>

class TstPlanViewModel : public QObject
{
    Q_OBJECT

private slots:
    void emptyRepositoryDoesNotCrash();
    void calculatesCountsFromSeventeenDays();
    void calculatesVisitedAndUpcomingFromLiveDate();
    void testUpcomingPortModelEdgeCases();
    void testFactoryAndRefresh();
    void segmentChromeAndCatalogWrites();
};

namespace {
DayRow day(const QDate &date, const QString &kind, const QString &portName,
           const QString &country, const QString &id = QString())
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    row.id = id.isEmpty() ? portName : id;
    if (!country.isEmpty())
        row.portTitle = portName + QStringLiteral(", ") + country;
    else
        row.portTitle = portName;
    return row;
}

QVector<DayRow> escapeDays()
{
    return {
        day(QDate(2026, 9, 26), QStringLiteral("embark"), QStringLiteral("New York"), QStringLiteral("USA")),
        day(QDate(2026, 9, 27), QStringLiteral("sea"), QStringLiteral("Atlantic"), QString()),
        day(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
        day(QDate(2026, 9, 29), QStringLiteral("port"), QStringLiteral("Sydney NS"), QStringLiteral("Canada")),
        day(QDate(2026, 9, 30), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 1), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 2), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 3), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 4), QStringLiteral("port"), QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal")),
        day(QDate(2026, 10, 5), QStringLiteral("sea"), QString(), QString()),
        day(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")),
        day(QDate(2026, 10, 7), QStringLiteral("port"), QStringLiteral("Gibraltar"), QStringLiteral("UK territory")),
        day(QDate(2026, 10, 8), QStringLiteral("port"), QStringLiteral("Motril"), QStringLiteral("Spain")),
        day(QDate(2026, 10, 9), QStringLiteral("port"), QStringLiteral("Melilla"), QStringLiteral("Spain")),
        day(QDate(2026, 10, 10), QStringLiteral("port"), QStringLiteral("Ibiza"), QStringLiteral("Spain")),
        day(QDate(2026, 10, 11), QStringLiteral("port"), QStringLiteral("Palma de Mallorca"), QStringLiteral("Spain")),
        day(QDate(2026, 10, 12), QStringLiteral("disembark"), QStringLiteral("Barcelona"), QStringLiteral("Spain")),
    };
}
} // namespace

void TstPlanViewModel::emptyRepositoryDoesNotCrash()
{
    PlanViewModel vm;
    QCOMPARE(vm.totalDays(), 0);
    QCOMPARE(vm.seaDaysCount(), 0);
    QCOMPARE(vm.portDaysCount(), 0);
    QCOMPARE(vm.currentDayNumber(), 0);
    QCOMPARE(vm.portsVisited(), 0);
    QCOMPARE(vm.upcomingPorts()->rowCount(), 0);

    FakeTripRepository fake;
    vm.setTripRepository(&fake);
    
    QCOMPARE(vm.totalDays(), 0);
    QCOMPARE(vm.seaDaysCount(), 0);
    QCOMPARE(vm.portDaysCount(), 0);
    QCOMPARE(vm.currentDayNumber(), 0);
    QCOMPARE(vm.portsVisited(), 0);
    QCOMPARE(vm.upcomingPorts()->rowCount(), 0);
}

void TstPlanViewModel::calculatesCountsFromSeventeenDays()
{
    FakeTripRepository fake;
    
    QVector<DayRow> days = escapeDays();
    for (int i = 0; i < days.size(); ++i) {
        days[i].dayNumber = i + 1;
    }
    
    fake.setDayRows(days);
    TripData visible;
    visible.dayNumber = 3;
    fake.setVisible(visible);

    PlanViewModel vm;
    vm.setTripRepository(&fake);

    QCOMPARE(vm.totalDays(), 17);
    QCOMPARE(vm.seaDaysCount(), 6);
    QCOMPARE(vm.portDaysCount(), 9);
    QCOMPARE(vm.currentDayNumber(), 3);
}

void TstPlanViewModel::calculatesVisitedAndUpcomingFromLiveDate()
{
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    TripData visible;
    // Live date is Oct 6
    visible.liveDate = QDate(2026, 10, 6);
    fake.setVisible(visible);

    PlanViewModel vm;
    vm.setTripRepository(&fake);

    // Ports visited: Halifax (Sep 28), Sydney NS (Sep 29), Ponta Delgada (Oct 4), Madeira (Oct 6) = 4
    QCOMPARE(vm.portsVisited(), 4);
    
    // Upcoming ports: Gibraltar (Oct 7), Motril (Oct 8), Melilla (Oct 9), Ibiza (Oct 10), Palma (Oct 11) = 5
    QCOMPARE(vm.upcomingPorts()->rowCount(), 5);
    
    auto *model = vm.upcomingPorts();
    QCOMPARE(model->data(model->index(0, 0), Qt::UserRole + 1).toString(), QStringLiteral("Gibraltar, UK territory"));
}

void TstPlanViewModel::testUpcomingPortModelEdgeCases()
{
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    TripData visible;
    visible.liveDate = QDate(2026, 10, 6);
    fake.setVisible(visible);

    PlanViewModel vm;
    vm.setTripRepository(&fake);

    auto *model = vm.upcomingPorts();
    QVERIFY(model != nullptr);

    // Test rowCount with valid parent
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);

    // Test data() with invalid index
    QCOMPARE(model->data(QModelIndex(), Qt::UserRole + 1), QVariant());
    QCOMPARE(model->data(model->index(-1, 0), Qt::UserRole + 1), QVariant());
    QCOMPARE(model->data(model->index(999, 0), Qt::UserRole + 1), QVariant());

    // Test data() for roles
    QModelIndex idx0 = model->index(0, 0);
    QCOMPARE(model->data(idx0, Qt::UserRole + 1).toString(), QStringLiteral("Gibraltar, UK territory"));
    QCOMPARE(model->data(idx0, Qt::UserRole + 2).toDate(), QDate(2026, 10, 7));
    QVERIFY(model->data(idx0, Qt::UserRole + 3).isValid() || model->data(idx0, Qt::UserRole + 3).toString().isEmpty());
    QCOMPARE(model->data(idx0, Qt::UserRole + 99), QVariant());

    // Test roleNames
    auto roles = model->roleNames();
    QCOMPARE(roles.value(Qt::UserRole + 1), QByteArray("portTitle"));
    QCOMPARE(roles.value(Qt::UserRole + 2), QByteArray("date"));
    QCOMPARE(roles.value(Qt::UserRole + 3), QByteArray("vehicleName"));
}

static bool s_attached = false;

void TstPlanViewModel::testFactoryAndRefresh()
{
    // Test setCreateAttach and create
    s_attached = false;
    PlanViewModel::setCreateAttach([](PlanViewModel *vm) {
        Q_UNUSED(vm);
        s_attached = true;
    });

    PlanViewModel *vm = PlanViewModel::create(nullptr, nullptr);
    QVERIFY(vm != nullptr);
    QVERIFY(s_attached);

    // Test repo switching and refresh
    FakeTripRepository fake1;
    FakeTripRepository fake2;
    vm->setTripRepository(&fake1);
    vm->setTripRepository(&fake1); // branch: m_trips == repo
    vm->refresh();

    vm->setTripRepository(&fake2); // branch: m_trips != repo, disconnects fake1
    vm->refresh();

    vm->setTripRepository(nullptr); // branch: null repo
    QCOMPARE(vm->totalDays(), 0);

    // create() caches one CppOwnership instance — do not delete.
    PlanViewModel::setCreateAttach(nullptr);
}

void TstPlanViewModel::segmentChromeAndCatalogWrites()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SegmentCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("segments.json")));
    store.clear();

    PlanViewModel vm(&store);
    QCOMPARE(vm.segmentCount(), 0);
    QVERIFY(!vm.hasSailSegment());
    QCOMPARE(vm.addCruise(QStringLiteral("NCL")), QString()); // no active trip

    QVERIFY(PlanViewModel::isKnownSegmentKind(QStringLiteral("sail")));
    QVERIFY(PlanViewModel::isKnownSegmentKind(QStringLiteral("flight")));
    QVERIFY(PlanViewModel::isKnownSegmentKind(QStringLiteral("drive")));
    QVERIFY(PlanViewModel::isKnownSegmentKind(QStringLiteral("stay")));
    QVERIFY(!PlanViewModel::isKnownSegmentKind(QStringLiteral("bus")));
    QCOMPARE(PlanViewModel::segmentKindLabel(QStringLiteral("sail")), QStringLiteral("Cruise"));
    QCOMPARE(PlanViewModel::segmentKindLabel(QStringLiteral("flight")), QStringLiteral("Flight"));
    QCOMPARE(PlanViewModel::segmentKindLabel(QStringLiteral("drive")), QStringLiteral("Drive"));
    QCOMPARE(PlanViewModel::segmentKindLabel(QStringLiteral("stay")), QStringLiteral("Stay"));
    QCOMPARE(PlanViewModel::segmentKindLabel(QStringLiteral("other")), QStringLiteral("other"));

    vm.setActiveTrip(QStringLiteral("t1"), QStringLiteral("Escape"), QStringLiteral("cruise"),
                     QStringLiteral("2026-09-26"), QStringLiteral("2026-10-12"));
    QCOMPARE(vm.tripName(), QStringLiteral("Escape"));
    QCOMPARE(vm.tripKindLabel(), QStringLiteral("Cruise"));
    QVERIFY(vm.tripDateSpan().contains(QStringLiteral("26 Sep")));

    QSignalSpy flightSpy(&vm, &PlanViewModel::openFlightSheet);
    QSignalSpy hotelSpy(&vm, &PlanViewModel::openHotelSheet);
    const QString sailId = vm.addCruise(QStringLiteral("NCL"));
    QVERIFY(!sailId.isEmpty());
    QVERIFY(vm.hasSailSegment());
    QCOMPARE(vm.addCruise(QStringLiteral("NCL")), sailId); // already has sail
    QVERIFY(!vm.addFlightSegment().isEmpty());
    QCOMPARE(flightSpy.count(), 1);
    QVERIFY(!vm.addStaySegment().isEmpty());
    QCOMPARE(hotelSpy.count(), 1);
    QVERIFY(!vm.addDriveSegment().isEmpty());
    QCOMPARE(vm.addSegment(QStringLiteral("bus"), QString()), QString());
    QCOMPARE(vm.segmentCount(), 4);

    auto *model = vm.segments();
    QVERIFY(model);
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);
    QCOMPARE(model->data(QModelIndex(), Qt::UserRole + 1), QVariant());
    const QModelIndex idx = model->index(0, 0);
    QVERIFY(!model->data(idx, Qt::UserRole + 1).toString().isEmpty());
    QCOMPARE(model->data(idx, Qt::UserRole + 2).toString(), QStringLiteral("sail"));
    QCOMPARE(model->data(idx, Qt::UserRole + 3).toString(), QStringLiteral("Cruise"));
    QCOMPARE(model->data(idx, Qt::UserRole + 4).toString(), QStringLiteral("NCL"));
    QCOMPARE(model->data(idx, Qt::UserRole + 99), QVariant());
    auto roles = model->roleNames();
    QCOMPARE(roles.value(Qt::UserRole + 1), QByteArray("segmentId"));

    SegmentCatalogStore other;
    other.setStoragePath(dir.filePath(QStringLiteral("other.json")));
    vm.setSegmentStore(&other);
    vm.setSegmentStore(&other);
    QCOMPARE(vm.segmentCount(), 0);

    vm.setActiveTrip(QStringLiteral("t2"), QStringLiteral("Road"), QStringLiteral("road"),
                     QStringLiteral("2026-06-01"), QString());
    QVERIFY(vm.tripDateSpan().contains(QStringLiteral("01 Jun")));
    vm.setActiveTrip(QStringLiteral("t3"), QStringLiteral("X"), QStringLiteral("general"),
                     QString(), QString());
    QVERIFY(vm.tripDateSpan().isEmpty());
}

QTEST_MAIN(TstPlanViewModel)
#include "tst_plan_view_model.moc"
