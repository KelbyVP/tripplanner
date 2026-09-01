// Brief 16. PortsViewModel: empty plate, land-day filter, last-good vs live,
// tap, and the ashore window. The repository is the only data seam.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QFile>
#include <QQmlEngine>
#include <QSignalSpy>

#include "AshoreWindow.h"
#include "PortsViewModel.h"
#include "fake/FakeTripRepository.h"

class TstPortsViewModel : public QObject
{
    Q_OBJECT

private slots:
    void emptyPlateHasThreeWordsAndNoRows();
    void createCallsAttachOnce();
    void createWithoutAttachStaysEmpty();
    void setRowsFiltersSeventeenToEleven();
    void setRowsDropsSeaEmptyNameAndForeignKind();
    void setRowsSortsByDateThenId();
    void setRowsOmitsInvalidDates();
    void halifaxFormatsNameAndDateLine();
    void emptyCountryIsDateOnly();
    void sydneyNsKeepsItsStoredName();
    void idleRepositoryPaintsNoFixtureTitles();
    void readyCalendarPaintsElevenLandDays();
    void firstPaintHappensBeforeTheReply();
    void statusZeroAfterSuccessKeepsElevenOffline();
    void emptyTwoHundredAfterElevenKeepsEleven();
    void seaOnlyReadyReplacesWithEmpty();
    void firstEmptyTwoHundredIsEmpty();
    void authFailAfterElevenKeepsEleven();
    void checkingWithLastGoodStaysReady();
    void oneRowHalifaxSnapshotPaintsOne();
    void liveMarkFollowsLiveDate();
    void seaLiveDateMarksNoRow();
    void activateRowEmitsTheDate();
    void activateRowOutOfRangeIsANoOp();
    void halifaxWindowUsesAshoreWindow();
    void emptyWindowPairHidesTheThirdLine();
    void modelGuardsHold();
    void checkingWithNoLandDaysIsEmpty();
    void overlayMissWithNoLandDaysStaysEmpty();
    void sourceHasNoForbiddenIncludes();
};

namespace {

int g_attachCalls = 0;

void markAttach(PortsViewModel *)
{
    ++g_attachCalls;
}

DayRow day(const QDate &date, const QString &kind, const QString &portName,
           const QString &country, const QString &id = QString())
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    row.id = id.isEmpty() ? portName : id;
    return row;
}

QVector<DayRow> escapeDays()
{
    return {
        day(QDate(2026, 9, 26), QStringLiteral("embark"), QStringLiteral("New York"),
            QStringLiteral("USA")),
        day(QDate(2026, 9, 27), QStringLiteral("sea"), QStringLiteral("Atlantic"),
            QString()),
        day(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"),
            QStringLiteral("Canada")),
        day(QDate(2026, 9, 29), QStringLiteral("port"), QStringLiteral("Sydney NS"),
            QStringLiteral("Canada")),
        day(QDate(2026, 9, 30), QStringLiteral("sea"),
            QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 1), QStringLiteral("sea"),
            QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 2), QStringLiteral("sea"),
            QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 3), QStringLiteral("sea"),
            QStringLiteral("Atlantic crossing"), QString()),
        day(QDate(2026, 10, 4), QStringLiteral("port"),
            QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal")),
        day(QDate(2026, 10, 5), QStringLiteral("sea"), QString(), QString()),
        day(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"),
            QStringLiteral("Portugal")),
        day(QDate(2026, 10, 7), QStringLiteral("port"), QStringLiteral("Gibraltar"),
            QStringLiteral("UK territory")),
        day(QDate(2026, 10, 8), QStringLiteral("port"), QStringLiteral("Motril"),
            QStringLiteral("Spain")),
        day(QDate(2026, 10, 9), QStringLiteral("port"), QStringLiteral("Melilla"),
            QStringLiteral("Spain")),
        day(QDate(2026, 10, 10), QStringLiteral("port"), QStringLiteral("Ibiza"),
            QStringLiteral("Spain")),
        day(QDate(2026, 10, 11), QStringLiteral("port"),
            QStringLiteral("Palma de Mallorca"), QStringLiteral("Spain")),
        day(QDate(2026, 10, 12), QStringLiteral("disembark"),
            QStringLiteral("Barcelona"), QStringLiteral("Spain")),
    };
}

QString roleString(const QAbstractItemModel *model, int row, const char *roleName)
{
    const int role = model->roleNames().key(roleName, -1);
    if (role < 0)
        return {};
    return model->data(model->index(row, 0), role).toString();
}

bool roleBool(const QAbstractItemModel *model, int row, const char *roleName)
{
    const int role = model->roleNames().key(roleName, -1);
    if (role < 0)
        return false;
    return model->data(model->index(row, 0), role).toBool();
}

QString readSource(const QString &relative)
{
    QFile source(QStringLiteral(TP_REPO_ROOT) + QLatin1Char('/') + relative);
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(source.readAll());
}

void overlay(FakeTripRepository *fake, QVector<DayRow> rows,
             SyncState state = SyncState::Ready)
{
    fake->setDayRows(std::move(rows));
    fake->setSource(Source::LastGood);
    fake->setState(state);
}

} // namespace

void TstPortsViewModel::emptyPlateHasThreeWordsAndNoRows()
{
    PortsViewModel ports(nullptr);
    QVERIFY(ports.isEmpty());
    QCOMPARE(ports.emptyLine(), QStringLiteral("No ports yet"));
    QCOMPARE(ports.emptyLine().split(QLatin1Char(' ')).size(), 3);
    QCOMPARE(ports.listState(), QStringLiteral("empty"));
    QCOMPARE(ports.ports()->rowCount(), 0);
}

void TstPortsViewModel::createWithoutAttachStaysEmpty()
{
    PortsViewModel::setCreateAttach(nullptr);
    PortsViewModel *ports = PortsViewModel::create(nullptr, nullptr);
    QVERIFY(ports);
    QVERIFY(ports->isEmpty());
    QCOMPARE(ports->tripRepository(), nullptr);
}

// Runs before createWithoutAttachStaysEmpty on purpose: that one builds the same cached
// singleton with no attach installed, and once it exists this test can never see the attach.
// Ports is a QML_SINGLETON. Pack and Memories cache the instance and keep it on C++
// ownership; Ports did neither, so every engine got a fresh model, attached it to the
// shared session again, and left the engine free to collect an object C++ still held.
void TstPortsViewModel::createCallsAttachOnce()
{
    g_attachCalls = 0;
    PortsViewModel::setCreateAttach(&markAttach);
    QQmlEngine engine;
    PortsViewModel *first = PortsViewModel::create(&engine, nullptr);
    QVERIFY(first);
    QCOMPARE(g_attachCalls, 1);
    PortsViewModel *second = PortsViewModel::create(&engine, nullptr);
    QCOMPARE(second, first);
    QCOMPARE(g_attachCalls, 1);
    QCOMPARE(QQmlEngine::objectOwnership(first), QQmlEngine::CppOwnership);
    PortsViewModel::setCreateAttach(nullptr);
}

void TstPortsViewModel::setRowsFiltersSeventeenToEleven()
{
    PortsViewModel ports(nullptr);
    ports.setRows(escapeDays());
    QCOMPARE(ports.ports()->rowCount(), 11);
    QVERIFY(!ports.isEmpty());
    QCOMPARE(roleString(ports.ports(), 0, "name"), QStringLiteral("New York"));
    QCOMPARE(ports.ports()->data(ports.ports()->index(0, 0), PortRowModel::DateRole)
                 .toDate(),
             QDate(2026, 9, 26));
    QCOMPARE(roleString(ports.ports(), 10, "name"), QStringLiteral("Barcelona"));
    QCOMPARE(ports.ports()->data(ports.ports()->index(10, 0), PortRowModel::DateRole)
                 .toDate(),
             QDate(2026, 10, 12));
}

void TstPortsViewModel::setRowsDropsSeaEmptyNameAndForeignKind()
{
    PortsViewModel ports(nullptr);
    ports.setRows({
        day(QDate(2026, 9, 27), QStringLiteral("sea"), QStringLiteral("Atlantic"),
            QString()),
        day(QDate(2026, 9, 28), QStringLiteral("port"), QString(),
            QStringLiteral("Canada")),
        day(QDate(2026, 9, 29), QStringLiteral("drive"), QStringLiteral("Halifax"),
            QStringLiteral("Canada")),
        day(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"),
            QStringLiteral("Canada")),
    });
    QCOMPARE(ports.ports()->rowCount(), 1);
    QCOMPARE(roleString(ports.ports(), 0, "name"), QStringLiteral("Halifax"));
}

void TstPortsViewModel::setRowsSortsByDateThenId()
{
    PortsViewModel ports(nullptr);
    ports.setRows({
        day(QDate(2026, 9, 29), QStringLiteral("port"), QStringLiteral("Sydney NS"),
            QStringLiteral("Canada"), QStringLiteral("b")),
        day(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"),
            QStringLiteral("Canada"), QStringLiteral("z")),
        day(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Also Halifax"),
            QStringLiteral("Canada"), QStringLiteral("a")),
    });
    QCOMPARE(ports.ports()->rowCount(), 3);
    QCOMPARE(roleString(ports.ports(), 0, "name"), QStringLiteral("Also Halifax"));
    QCOMPARE(roleString(ports.ports(), 1, "name"), QStringLiteral("Halifax"));
    QCOMPARE(roleString(ports.ports(), 2, "name"), QStringLiteral("Sydney NS"));
}

void TstPortsViewModel::setRowsOmitsInvalidDates()
{
    PortsViewModel ports(nullptr);
    ports.setRows({
        day(QDate(), QStringLiteral("port"), QStringLiteral("Nowhere"),
            QStringLiteral("Canada")),
        day(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"),
            QStringLiteral("Canada")),
    });
    QCOMPARE(ports.ports()->rowCount(), 1);
    QCOMPARE(roleString(ports.ports(), 0, "name"), QStringLiteral("Halifax"));
}

void TstPortsViewModel::halifaxFormatsNameAndDateLine()
{
    PortsViewModel ports(nullptr);
    ports.setRows({day(QDate(2026, 9, 28), QStringLiteral("port"),
                       QStringLiteral("Halifax"), QStringLiteral("Canada"))});
    QCOMPARE(roleString(ports.ports(), 0, "name"), QStringLiteral("Halifax"));
    QCOMPARE(roleString(ports.ports(), 0, "dateLine"),
             QStringLiteral("28 Sep ") + QChar(0x00B7) + QStringLiteral(" Canada"));
}

void TstPortsViewModel::emptyCountryIsDateOnly()
{
    PortsViewModel ports(nullptr);
    ports.setRows({day(QDate(2026, 9, 28), QStringLiteral("port"),
                       QStringLiteral("Halifax"), QString())});
    QCOMPARE(roleString(ports.ports(), 0, "dateLine"), QStringLiteral("28 Sep"));
}

void TstPortsViewModel::sydneyNsKeepsItsStoredName()
{
    PortsViewModel ports(nullptr);
    ports.setRows({day(QDate(2026, 9, 29), QStringLiteral("port"),
                       QStringLiteral("Sydney NS"), QStringLiteral("Canada"))});
    QCOMPARE(roleString(ports.ports(), 0, "name"), QStringLiteral("Sydney NS"));
}

void TstPortsViewModel::idleRepositoryPaintsNoFixtureTitles()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays(), SyncState::Idle);
    fake.setSource(Source::Fixture);
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    QVERIFY(ports.isEmpty());
    QCOMPARE(ports.listState(), QStringLiteral("empty"));
    QCOMPARE(ports.ports()->rowCount(), 0);
}

void TstPortsViewModel::readyCalendarPaintsElevenLandDays()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays());
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    QCOMPARE(ports.ports()->rowCount(), 11);
    QCOMPARE(ports.listState(), QStringLiteral("ready"));
    QCOMPARE(roleString(ports.ports(), 0, "name"), QStringLiteral("New York"));
    QCOMPARE(roleString(ports.ports(), 10, "name"), QStringLiteral("Barcelona"));
}

void TstPortsViewModel::firstPaintHappensBeforeTheReply()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays());
    fake.holdRefresh = true;
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    QCOMPARE(ports.ports()->rowCount(), 11);
    ports.refresh();
    QCOMPARE(fake.refreshCalls, 1);
    QCOMPARE(ports.ports()->rowCount(), 11);
}

void TstPortsViewModel::statusZeroAfterSuccessKeepsElevenOffline()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays());
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    QCOMPARE(ports.ports()->rowCount(), 11);
    fake.setState(SyncState::Offline);
    ports.refresh();
    QCOMPARE(ports.ports()->rowCount(), 11);
    QCOMPARE(ports.listState(), QStringLiteral("offline"));
}

void TstPortsViewModel::emptyTwoHundredAfterElevenKeepsEleven()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays());
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    fake.setState(SyncState::Failed);
    ports.refresh();
    QCOMPARE(ports.ports()->rowCount(), 11);
    QCOMPARE(ports.listState(), QStringLiteral("ready"));
}

void TstPortsViewModel::seaOnlyReadyReplacesWithEmpty()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays());
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    overlay(&fake,
            {day(QDate(2026, 9, 27), QStringLiteral("sea"), QStringLiteral("Atlantic"),
                 QString())},
            SyncState::Ready);
    ports.refresh();
    QVERIFY(ports.isEmpty());
    QCOMPARE(ports.listState(), QStringLiteral("empty"));
}

void TstPortsViewModel::firstEmptyTwoHundredIsEmpty()
{
    FakeTripRepository fake;
    fake.setSource(Source::Fixture);
    fake.setState(SyncState::Failed);
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    QVERIFY(ports.isEmpty());
    QCOMPARE(ports.listState(), QStringLiteral("empty"));
}

void TstPortsViewModel::authFailAfterElevenKeepsEleven()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays());
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    fake.setState(SyncState::Failed);
    fake.setLastError({QStringLiteral("401"), {}, {}});
    ports.refresh();
    QCOMPARE(ports.ports()->rowCount(), 11);
    QCOMPARE(ports.listState(), QStringLiteral("ready"));
}

void TstPortsViewModel::checkingWithLastGoodStaysReady()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays(), SyncState::Checking);
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    QCOMPARE(ports.ports()->rowCount(), 11);
    QCOMPARE(ports.listState(), QStringLiteral("ready"));
}

void TstPortsViewModel::oneRowHalifaxSnapshotPaintsOne()
{
    FakeTripRepository fake;
    overlay(&fake, {day(QDate(2026, 9, 28), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada"))});
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    QCOMPARE(ports.ports()->rowCount(), 1);
    QCOMPARE(roleString(ports.ports(), 0, "name"), QStringLiteral("Halifax"));
}

void TstPortsViewModel::liveMarkFollowsLiveDate()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays());
    TripData visible;
    visible.liveDate = QDate(2026, 9, 28);
    fake.setVisible(visible);
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    QCOMPARE(roleBool(ports.ports(), 1, "isLive"), true);
    QCOMPARE(roleBool(ports.ports(), 0, "isLive"), false);
}

void TstPortsViewModel::seaLiveDateMarksNoRow()
{
    FakeTripRepository fake;
    overlay(&fake, escapeDays());
    TripData visible;
    visible.liveDate = QDate(2026, 9, 27);
    fake.setVisible(visible);
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    for (int i = 0; i < ports.ports()->rowCount(); ++i)
        QCOMPARE(roleBool(ports.ports(), i, "isLive"), false);
}

void TstPortsViewModel::activateRowEmitsTheDate()
{
    PortsViewModel ports(nullptr);
    ports.setRows(escapeDays());
    QSignalSpy spy(&ports, &PortsViewModel::rowActivated);
    ports.activateRow(1);
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toDate(), QDate(2026, 9, 28));
}

void TstPortsViewModel::activateRowOutOfRangeIsANoOp()
{
    PortsViewModel ports(nullptr);
    ports.setRows(escapeDays());
    QSignalSpy spy(&ports, &PortsViewModel::rowActivated);
    ports.activateRow(-1);
    ports.activateRow(99);
    QCOMPARE(spy.count(), 0);
}

void TstPortsViewModel::halifaxWindowUsesAshoreWindow()
{
    DayRow halifax = day(QDate(2026, 9, 28), QStringLiteral("port"),
                         QStringLiteral("Halifax"), QStringLiteral("Canada"));
    halifax.gangwayOpenMin = 480;
    halifax.allAboardMin = 990;
    PortsViewModel ports(nullptr);
    ports.setRows({halifax});
    QCOMPARE(roleString(ports.ports(), 0, "window"),
             AshoreWindow::format(480, 990));
}

void TstPortsViewModel::emptyWindowPairHidesTheThirdLine()
{
    PortsViewModel ports(nullptr);
    ports.setRows({day(QDate(2026, 9, 26), QStringLiteral("embark"),
                       QStringLiteral("New York"), QStringLiteral("USA"))});
    QVERIFY(roleString(ports.ports(), 0, "window").isEmpty());
}

void TstPortsViewModel::modelGuardsHold()
{
    PortsViewModel ports(nullptr);
    ports.setRows({day(QDate(2026, 9, 28), QStringLiteral("port"),
                       QStringLiteral("Halifax"), QStringLiteral("Canada"))});
    ports.setRows({day(QDate(2026, 9, 28), QStringLiteral("port"),
                       QStringLiteral("Halifax"), QStringLiteral("Canada"))});
    QCOMPARE(ports.ports()->rowCount(), 1);
    QCOMPARE(ports.ports()->rowCount(ports.ports()->index(0, 0)), 0);
    QVERIFY(!ports.ports()->data(QModelIndex()).isValid());
    QVERIFY(!ports.ports()->data(ports.ports()->index(0, 0), Qt::DisplayRole).isValid());
}

void TstPortsViewModel::checkingWithNoLandDaysIsEmpty()
{
    FakeTripRepository fake;
    overlay(&fake,
            {day(QDate(2026, 9, 27), QStringLiteral("sea"), QStringLiteral("Atlantic"),
                 QString())},
            SyncState::Checking);
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    QVERIFY(ports.isEmpty());
    QCOMPARE(ports.listState(), QStringLiteral("empty"));
}

void TstPortsViewModel::overlayMissWithNoLandDaysStaysEmpty()
{
    FakeTripRepository fake;
    overlay(&fake, {}, SyncState::Offline);
    PortsViewModel ports(nullptr);
    ports.setTripRepository(&fake);
    ports.refresh();
    QVERIFY(ports.isEmpty());
    QCOMPARE(ports.listState(), QStringLiteral("empty"));
    fake.setState(SyncState::Failed);
    ports.refresh();
    QVERIFY(ports.isEmpty());
    QCOMPARE(ports.listState(), QStringLiteral("empty"));
}

void TstPortsViewModel::sourceHasNoForbiddenIncludes()
{
    const QString header = readSource(QStringLiteral("client/PortsViewModel.h"));
    const QString body = readSource(QStringLiteral("client/PortsViewModel.cpp"));
    const QString qml = readSource(QStringLiteral("client/qml/PortsScreen.qml"));
    QVERIFY(!header.isEmpty());
    QVERIFY(!body.isEmpty());
    QVERIFY(!qml.isEmpty());
    QVERIFY(!header.contains(QStringLiteral("QNetwork")));
    QVERIFY(!header.contains(QStringLiteral("AssetChannel")));
    QVERIFY(!header.contains(QStringLiteral("DayIdentityChannel")));
    QVERIFY(!header.contains(QStringLiteral("ArtworkSession")));
    QVERIFY(!body.contains(QStringLiteral("FixtureTrip")));
    QVERIFY(!body.contains(QStringLiteral("new ArtworkSession")));
    QVERIFY(!body.contains(QStringLiteral("ArtworkSession::instance")));
    QVERIFY(!qml.contains(QStringLiteral("No ports yet")));
    QVERIFY(!qml.contains(QStringLiteral("http")));
    QVERIFY(!qml.contains(QStringLiteral("QNetwork")));
    QVERIFY(!qml.contains(QStringLiteral(":8091")));
    QVERIFY(!qml.contains(QStringLiteral("fixtureBanner")));
}

QTEST_MAIN(TstPortsViewModel)
#include "tst_ports_view_model.moc"
