// LeaveByViewModel: the fixture-to-Leave-by seam, including the alert ladder.
#include "TpNoModalDialogs.h"
#include "TpPropertySweep.h"

#include <QtTest>
#include <QColor>
#include <QDate>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QStandardItemModel>

#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "LeaveByViewModel.h"
#include "SkinCatalogue.h"
#include "SkinController.h"

#include <memory>
#include <vector>

class TstLeaveByViewModel : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void leaveByReadsFixture();
    void leaveByReadsEveryProperty();
    void leaveByMetaIsComposed();
    void clockLineIsComposed();
    void clockLineDropsASpaceWhenAHalfIsEmpty();
    void leaveByWithoutFixtureIsEmpty();
    void borderStateLadder_data();
    void borderStateLadder();
    void demoStateSetsBorderState_data();
    void demoStateSetsBorderState();
    void repeatedOffsetDoesNotEmit();
    void slackChangeNotifiesOnlyTheAlertProperties();
    void skinCycleEmitsBorderColorChanged();
    void setFixtureNotifiesOnce();
    void leaveByNotifiesWhenAttachedFixtureChanges();
    void setFixtureDisconnectsTheOldFixture();
    void fixtureBannerReadsTheLabel();
    void leaveByChromeStringsAreComposed();
    void groupRowsExposeBehindAndDotColor();
    void groupRowAlertIsBehind();
    void journeyProgressClamped_data();
    void journeyProgressClamped();
    void demoApiIsNotQml();
    void singletonFactoryWiresTheFixture();
    void halifaxHasLeaveBy();
    void seaDayHasEmptyLeaveBy();
    void hasLeaveByFollowsLeaveByText();
    void sydneyHasEmptyLeaveByAndLiveRestoresHalifax();

private:
    ITripRepository *wrap(FixtureTrip *trip)
    {
        if (!trip)
            return nullptr;
        m_repos.push_back(std::make_unique<FixtureRepository>(trip));
        return m_repos.back().get();
    }

    FixtureTrip m_fixture{nullptr};
    std::vector<std::unique_ptr<FixtureRepository>> m_repos;
};

static QColor ladderColor(const QString &state)
{
    const SkinTokens &tokens = SkinController::instance()->tokens();
    if (state == QLatin1String("warn"))
        return tokens.warn;
    if (state == QLatin1String("alert"))
        return tokens.alert;
    return tokens.ok;
}

void TstLeaveByViewModel::init()
{
    m_repos.clear();
    QVERIFY(m_fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
}

void TstLeaveByViewModel::cleanup()
{
    SkinController::instance()->setSkin(QStringLiteral("programme"));
}

void TstLeaveByViewModel::leaveByReadsFixture()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));
    QCOMPARE(vm.slackMinutes(), 80);
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
    QCOMPARE(vm.positionLabel(), QStringLiteral("GPS"));
    QCOMPARE(vm.groupTitle(), QStringLiteral("YOUR GROUP"));
    QCOMPARE(vm.journeyProgress(), 0.62);
    QVERIFY(vm.groupRows());
    QCOMPARE(vm.groupRows()->rowCount(), 2);
}

void TstLeaveByViewModel::leaveByReadsEveryProperty()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    tpSweepProperties(&vm);
}

void TstLeaveByViewModel::leaveByMetaIsComposed()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.leaveByMeta(),
             QStringLiteral("All aboard 4:30 · 18 min walk + buffer"));
}

void TstLeaveByViewModel::clockLineIsComposed()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
}

void TstLeaveByViewModel::clockLineDropsASpaceWhenAHalfIsEmpty()
{
    FixtureTrip emptyClock(nullptr);
    const QString clockPath = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-clock.json"));
    QFile clockFile(clockPath);
    QVERIFY(clockFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    clockFile.write(R"({"clockLabel":"","shipTimeLabel":"ship time"})");
    clockFile.close();
    QVERIFY(emptyClock.load(clockPath));

    LeaveByViewModel clockVm(nullptr);
    clockVm.setTripRepository(wrap(&emptyClock));
    QCOMPARE(clockVm.clockLine(), QStringLiteral("ship time"));
    QFile::remove(clockPath);

    FixtureTrip emptyShip(nullptr);
    const QString shipPath = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-ship.json"));
    QFile shipFile(shipPath);
    QVERIFY(shipFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    shipFile.write(R"({"clockLabel":"2:47","shipTimeLabel":""})");
    shipFile.close();
    QVERIFY(emptyShip.load(shipPath));

    LeaveByViewModel shipVm(nullptr);
    shipVm.setTripRepository(wrap(&emptyShip));
    QCOMPARE(shipVm.clockLine(), QStringLiteral("2:47"));
    QFile::remove(shipPath);
}

void TstLeaveByViewModel::leaveByWithoutFixtureIsEmpty()
{
    LeaveByViewModel vm(nullptr);
    QVERIFY(vm.leaveBy().isEmpty());
    QVERIFY(!vm.hasLeaveBy());
    QVERIFY(vm.leaveByMeta().isEmpty());
    QVERIFY(vm.clockLine().isEmpty());
    QVERIFY(vm.fixtureBanner().isEmpty());
    QCOMPARE(vm.journeyProgress(), 0.0);
    QVERIFY(vm.groupRows());
    QCOMPARE(vm.groupRows()->rowCount(), 0);
    QCOMPARE(vm.borderState(), QStringLiteral("warn"));
    QCOMPARE(vm.borderColor(), ladderColor(QStringLiteral("warn")));
}

void TstLeaveByViewModel::borderStateLadder_data()
{
    QTest::addColumn<int>("offset");
    QTest::addColumn<QString>("expected");

    QTest::newRow("full slack") << 0 << "ok";
    QTest::newRow("ok at 31") << 49 << "ok";
    QTest::newRow("ok boundary at 30") << 50 << "ok";
    QTest::newRow("warn boundary at 29") << 51 << "warn";
    QTest::newRow("warn at 1") << 79 << "warn";
    QTest::newRow("warn boundary at 0") << 80 << "warn";
    QTest::newRow("alert boundary at -1") << 81 << "alert";
    QTest::newRow("alert deep") << 200 << "alert";
}

void TstLeaveByViewModel::borderStateLadder()
{
    QFETCH(int, offset);
    QFETCH(QString, expected);

    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setDemoOffsetMinutes(offset);

    QCOMPARE(vm.borderState(), expected);
    QCOMPARE(vm.borderColor(), ladderColor(expected));
}

void TstLeaveByViewModel::demoStateSetsBorderState_data()
{
    QTest::addColumn<QString>("state");
    QTest::addColumn<bool>("withFixture");
    QTest::addColumn<QString>("expected");

    QTest::newRow("ok") << "ok" << true << "ok";
    QTest::newRow("warn") << "warn" << true << "warn";
    QTest::newRow("alert") << "alert" << true << "alert";
    QTest::newRow("unknown") << "sideways" << true << "ok";
    QTest::newRow("ok no fixture") << "ok" << false << "ok";
    QTest::newRow("warn no fixture") << "warn" << false << "warn";
    QTest::newRow("alert no fixture") << "alert" << false << "alert";
    QTest::newRow("unknown no fixture") << "sideways" << false << "warn";
}

void TstLeaveByViewModel::demoStateSetsBorderState()
{
    QFETCH(QString, state);
    QFETCH(bool, withFixture);
    QFETCH(QString, expected);

    LeaveByViewModel vm(nullptr);
    if (withFixture)
        vm.setTripRepository(wrap(&m_fixture));
    vm.setDemoState(state);

    QCOMPARE(vm.borderState(), expected);
    QCOMPARE(vm.borderColor(), ladderColor(expected));
}

void TstLeaveByViewModel::repeatedOffsetDoesNotEmit()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setDemoOffsetMinutes(20);

    QSignalSpy spy(&vm, &LeaveByViewModel::borderStateChanged);
    vm.setDemoOffsetMinutes(20);
    QCOMPARE(spy.count(), 0);

    vm.setDemoOffsetMinutes(21);
    QCOMPARE(spy.count(), 1);
}

void TstLeaveByViewModel::slackChangeNotifiesOnlyTheAlertProperties()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QSignalSpy slack(&vm, &LeaveByViewModel::slackMinutesChanged);
    QSignalSpy color(&vm, &LeaveByViewModel::borderColorChanged);
    QSignalSpy fixture(&vm, &LeaveByViewModel::fixtureChanged);

    vm.setDemoOffsetMinutes(40);
    QCOMPARE(slack.count(), 1);
    QCOMPARE(color.count(), 1);
    QCOMPARE(fixture.count(), 0);
}

void TstLeaveByViewModel::skinCycleEmitsBorderColorChanged()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    SkinController *skin = SkinController::instance();
    const QString before = skin->skinId();
    QSignalSpy color(&vm, &LeaveByViewModel::borderColorChanged);
    skin->cycle();
    QCOMPARE(color.count(), 1);
    skin->setSkin(before);
}

void TstLeaveByViewModel::setFixtureNotifiesOnce()
{
    LeaveByViewModel vm(nullptr);
    QSignalSpy fixture(&vm, &LeaveByViewModel::fixtureChanged);
    QSignalSpy slack(&vm, &LeaveByViewModel::slackMinutesChanged);
    QSignalSpy border(&vm, &LeaveByViewModel::borderStateChanged);
    QSignalSpy color(&vm, &LeaveByViewModel::borderColorChanged);

    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(fixture.count(), 1);
    QCOMPARE(slack.count(), 1);
    QCOMPARE(border.count(), 1);
    QCOMPARE(color.count(), 1);
}

void TstLeaveByViewModel::leaveByNotifiesWhenAttachedFixtureChanges()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QSignalSpy fixture(&vm, &LeaveByViewModel::fixtureChanged);
    QSignalSpy slack(&vm, &LeaveByViewModel::slackMinutesChanged);
    QSignalSpy border(&vm, &LeaveByViewModel::borderStateChanged);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-leave-trip-changed.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"leaveBy":"2:00","slackMinutes":10})");
    f.close();
    QVERIFY(m_fixture.load(path));

    QCOMPARE(fixture.count(), 1);
    QCOMPARE(slack.count(), 1);
    QCOMPARE(border.count(), 1);
    QCOMPARE(vm.leaveBy(), QStringLiteral("2:00"));
    QCOMPARE(vm.slackMinutes(), 10);
    QFile::remove(path);
}

void TstLeaveByViewModel::setFixtureDisconnectsTheOldFixture()
{
    FixtureTrip other(nullptr);
    QVERIFY(other.load(QStringLiteral(TP_FIXTURE_JSON)));

    LeaveByViewModel leaveBy(nullptr);
    leaveBy.setTripRepository(wrap(&m_fixture));
    leaveBy.setTripRepository(wrap(&other));

    QSignalSpy leaveByFixture(&leaveBy, &LeaveByViewModel::fixtureChanged);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-old-leave.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"leaveBy":"1:00"})");
    f.close();

    QVERIFY(m_fixture.load(path));
    QCOMPARE(leaveByFixture.count(), 0);

    QVERIFY(other.load(path));
    QCOMPARE(leaveByFixture.count(), 1);
    QFile::remove(path);
}

void TstLeaveByViewModel::fixtureBannerReadsTheLabel()
{
    LeaveByViewModel leaveBy(nullptr);
    leaveBy.setTripRepository(wrap(&m_fixture));
    QCOMPARE(leaveBy.fixtureBanner(), QStringLiteral("design fixture - not sync"));
}

void TstLeaveByViewModel::leaveByChromeStringsAreComposed()
{
    LeaveByViewModel vm(nullptr);
    QCOMPARE(vm.liveLine(), QStringLiteral("Live · works without signal"));
    QCOMPARE(vm.pageTitle(), QStringLiteral("Time to start back"));
    QCOMPARE(vm.leaveByLabel(), QStringLiteral("LEAVE BY"));
    QCOMPARE(vm.standbyTitle(), QStringLiteral("Port agent · on standby"));
    QCOMPARE(vm.standbyMeta(), QStringLiteral("Shown if you fall behind"));
    QCOMPARE(vm.backLabel(), QStringLiteral("Back"));
}

void TstLeaveByViewModel::groupRowsExposeBehindAndDotColor()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QAbstractItemModel *model = vm.groupRows();
    QVERIFY(model);
    const QHash<int, QByteArray> roles = model->roleNames();
    QVERIFY(roles.values().contains("behind"));
    QVERIFY(roles.values().contains("dotColor"));
    const int behindRole = roles.key("behind");
    const int colorRole = roles.key("dotColor");
    const SkinTokens &tokens = SkinController::instance()->tokens();
    QCOMPARE(model->data(model->index(0, 0), behindRole).toBool(), false);
    QCOMPARE(model->data(model->index(1, 0), behindRole).toBool(), true);
    QCOMPARE(model->data(model->index(0, 0), colorRole).value<QColor>(), tokens.navy);
    QCOMPARE(model->data(model->index(1, 0), colorRole).value<QColor>(), tokens.warn);
    QCOMPARE(model->data(model->index(0, 0), roles.key("line")).toString(),
             QStringLiteral("Kelby · near you"));
    QVERIFY(!model->data(QModelIndex(), Qt::DisplayRole).isValid());
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);

    QStandardItemModel other;
    other.appendRow(new QStandardItem(QStringLiteral("x")));
    QVERIFY(!model->data(other.index(0, 0), behindRole).isValid());
}

void TstLeaveByViewModel::groupRowAlertIsBehind()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-alert-dot.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"groupRows":[{"dot":"alert","line":"Late"},{"dot":"ok","line":"On time"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    QAbstractItemModel *model = vm.groupRows();
    const QHash<int, QByteArray> roles = model->roleNames();
    const SkinTokens &tokens = SkinController::instance()->tokens();
    QCOMPARE(model->data(model->index(0, 0), roles.key("behind")).toBool(), true);
    QCOMPARE(model->data(model->index(0, 0), roles.key("dotColor")).value<QColor>(), tokens.warn);
    QCOMPARE(model->data(model->index(1, 0), roles.key("behind")).toBool(), false);
    QCOMPARE(model->data(model->index(1, 0), roles.key("dotColor")).value<QColor>(), tokens.navy);
    QFile::remove(path);
}

void TstLeaveByViewModel::journeyProgressClamped_data()
{
    QTest::addColumn<double>("raw");
    QTest::addColumn<double>("expected");

    QTest::newRow("below") << -0.2 << 0.0;
    QTest::newRow("zero") << 0.0 << 0.0;
    QTest::newRow("one") << 1.0 << 1.0;
    QTest::newRow("above") << 1.4 << 1.0;
}

void TstLeaveByViewModel::journeyProgressClamped()
{
    QFETCH(double, raw);
    QFETCH(double, expected);

    const QJsonObject obj{{QStringLiteral("journeyProgress"), raw}};
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-progress.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(QJsonDocument(obj).toJson());
    f.close();

    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    QCOMPARE(vm.journeyProgress(), expected);
    QFile::remove(path);
}

void TstLeaveByViewModel::demoApiIsNotQml()
{
    LeaveByViewModel vm(nullptr);
    const QMetaObject *meta = vm.metaObject();
    QCOMPARE(meta->indexOfProperty("borderState"), -1);
    QCOMPARE(meta->indexOfProperty("demoOffsetMinutes"), -1);
    QCOMPARE(meta->indexOfMethod("setDemoState(QString)"), -1);
}

void TstLeaveByViewModel::singletonFactoryWiresTheFixture()
{
    QQmlEngine engine;
    LeaveByViewModel *leaveBy = LeaveByViewModel::create(&engine, nullptr);
    QVERIFY(leaveBy);
    QCOMPARE(leaveBy->leaveBy(), QStringLiteral("3:05"));
    delete leaveBy;
}

void TstLeaveByViewModel::halifaxHasLeaveBy()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));
    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(m_fixture.data().date, QDate(2026, 9, 28));
}

void TstLeaveByViewModel::seaDayHasEmptyLeaveBy()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));
    QVERIFY(vm.hasLeaveBy());

    m_fixture.selectPrevDay();
    QCOMPARE(m_fixture.data().dayKind, QStringLiteral("sea"));
    QVERIFY(vm.leaveBy().isEmpty());
    QVERIFY(!vm.hasLeaveBy());
}

void TstLeaveByViewModel::hasLeaveByFollowsLeaveByText()
{
    LeaveByViewModel bare(nullptr);
    QVERIFY(bare.leaveBy().isEmpty());
    QVERIFY(!bare.hasLeaveBy());

    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));
    QVERIFY(vm.hasLeaveBy());

    m_fixture.selectPrevDay();
    QCOMPARE(m_fixture.data().dayKind, QStringLiteral("sea"));
    QVERIFY(vm.leaveBy().isEmpty());
    QVERIFY(!vm.hasLeaveBy());
}

void TstLeaveByViewModel::sydneyHasEmptyLeaveByAndLiveRestoresHalifax()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(m_fixture.data().date, QDate(2026, 9, 28));
    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));

    m_fixture.selectNextDay();
    QCOMPARE(m_fixture.data().date, QDate(2026, 9, 29));
    QCOMPARE(m_fixture.data().portTitle, QStringLiteral("Sydney NS, Canada"));
    QVERIFY(!vm.hasLeaveBy());
    QVERIFY(vm.leaveBy().isEmpty());

    m_fixture.selectLiveDay();
    QCOMPARE(m_fixture.data().date, QDate(2026, 9, 28));
    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));
}

QTEST_MAIN(TstLeaveByViewModel)
#include "tst_leave_by_view_model.moc"
