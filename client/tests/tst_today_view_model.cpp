// TodayViewModel: the fixture-to-Today seam.
#include "TpNoModalDialogs.h"
#include "TpPropertySweep.h"

#include <QtTest>
#include <QColor>
#include <QQmlEngine>
#include <QStandardItemModel>

#include "FixtureTrip.h"
#include "TodayViewModel.h"
#include "SkinController.h"

class TstTodayViewModel : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void todayReadsFixture();
    void todayReadsEveryProperty();
    void dateLabelComesFromTheFixture();
    void journalLineNamesTheShipAndTheDay();
    void stampReadsThePortAndTheVoyageDate();
    void stampDropsTheRegionWhenThePortHasNone();
    void postcardCaptionNamesTheTown();
    void ashoreRangeComesFromTheFixture();
    void selectionDrivesTheDetailText();
    void selectionFallsBackToTheNoteLine();
    void selectionOutOfRangeReadsEmpty();
    void repeatedSelectionDoesNotEmit();
    void selectionClampsWhenListShrinks();
    void selectionResetsWhenListEmpties();
    void todayWithoutFixtureIsEmpty();
    void occasionModelCarriesNamedRoles();
    void occasionModelCarriesTheDiaryRoles();
    void occasionModelRejectsBadIndexAndRole();
    void occasionModelCountsNoChildRows();
    void todayNotifiesWhenAttachedFixtureChanges();
    void setFixtureDisconnectsTheOldFixture();
    void fixtureBannerReadsTheLabel();
    void todayCloseLabelIsComposed();
    void toastStringsAreComposed();
    void singletonFactoryWiresTheFixture();

private:
    FixtureTrip m_fixture{nullptr};
};

void TstTodayViewModel::init()
{
    QVERIFY(m_fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
}

void TstTodayViewModel::todayReadsFixture()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);

    QCOMPARE(vm.dateLabel(), QStringLiteral("Tuesday, September 29"));
    QVERIFY(vm.occasions());
    QCOMPARE(vm.occasions()->rowCount(), 5);
}

void TstTodayViewModel::todayReadsEveryProperty()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    tpSweepProperties(&vm);
}

void TstTodayViewModel::dateLabelComesFromTheFixture()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    QCOMPARE(vm.dateLabel(), QStringLiteral("Tuesday, September 29"));
}

void TstTodayViewModel::journalLineNamesTheShipAndTheDay()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 4 of 16"));
}

void TstTodayViewModel::stampReadsThePortAndTheVoyageDate()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
    QCOMPARE(vm.stampRegion(), QStringLiteral("CANADA"));
    QCOMPARE(vm.stampDate(), QStringLiteral("29 SEP 2026"));
}

void TstTodayViewModel::stampDropsTheRegionWhenThePortHasNone()
{
    FixtureTrip oneWord(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-one-word-port.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"portTitle":"Positano"})");
    f.close();
    QVERIFY(oneWord.load(path));

    TodayViewModel vm(nullptr);
    vm.setFixture(&oneWord);
    QCOMPARE(vm.stampPlace(), QStringLiteral("POSITANO"));
    QVERIFY(vm.stampRegion().isEmpty());
    QFile::remove(path);
}

void TstTodayViewModel::postcardCaptionNamesTheTown()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    QCOMPARE(vm.postcardCaption(),
             QStringLiteral("Halifax — the morning we went ashore"));
}

void TstTodayViewModel::ashoreRangeComesFromTheFixture()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    QCOMPARE(vm.ashoreRange(), QStringLiteral("ashore 8:00 – 4:30"));
}

void TstTodayViewModel::selectionDrivesTheDetailText()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);

    vm.setSelectedOccasion(0);
    QCOMPARE(vm.selectedOccasion(), 0);
    QCOMPARE(vm.detailTime(), QStringLiteral("7:30 AM"));
    QCOMPARE(vm.detailName(), QStringLiteral("Breakfast"));
    QVERIFY(vm.detailBody().contains(QStringLiteral("Garden Cafe")));
}

void TstTodayViewModel::selectionFallsBackToTheNoteLine()
{
    FixtureTrip bare(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-no-detail.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"occasions":[{"time":"1:00","name":"Walk","note":"Flat shoes"}]})");
    f.close();
    QVERIFY(bare.load(path));

    TodayViewModel vm(nullptr);
    vm.setFixture(&bare);
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailBody(), QStringLiteral("Flat shoes"));
    QFile::remove(path);
}

void TstTodayViewModel::selectionOutOfRangeReadsEmpty()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);

    vm.setSelectedOccasion(99);
    QVERIFY(vm.detailTime().isEmpty());
    QVERIFY(vm.detailName().isEmpty());
    QVERIFY(vm.detailBody().isEmpty());

    vm.setSelectedOccasion(-1);
    QVERIFY(vm.detailTime().isEmpty());
}

void TstTodayViewModel::repeatedSelectionDoesNotEmit()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    vm.setSelectedOccasion(2);

    QSignalSpy spy(&vm, &TodayViewModel::selectedOccasionChanged);
    vm.setSelectedOccasion(2);
    QCOMPARE(spy.count(), 0);
    vm.setSelectedOccasion(3);
    QCOMPARE(spy.count(), 1);
}

void TstTodayViewModel::selectionClampsWhenListShrinks()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    vm.setSelectedOccasion(4);
    QCOMPARE(vm.selectedOccasion(), 4);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-shrink.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"occasions":[{"time":"1:00","name":"A"},{"time":"2:00","name":"B"}]})");
    f.close();
    QVERIFY(m_fixture.load(path));
    QCOMPARE(vm.selectedOccasion(), 1);
    QCOMPARE(vm.detailName(), QStringLiteral("B"));
    QFile::remove(path);
}

void TstTodayViewModel::selectionResetsWhenListEmpties()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    vm.setSelectedOccasion(2);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-occ.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"occasions":[]})");
    f.close();
    QVERIFY(m_fixture.load(path));
    QCOMPARE(vm.selectedOccasion(), -1);
    QVERIFY(vm.detailName().isEmpty());
    QFile::remove(path);
}

void TstTodayViewModel::todayWithoutFixtureIsEmpty()
{
    TodayViewModel vm(nullptr);
    QVERIFY(vm.heroSource().isEmpty());
    QVERIFY(vm.dateLabel().isEmpty());
    QVERIFY(vm.detailName().isEmpty());
    QVERIFY(vm.journalLine().isEmpty());
    QVERIFY(vm.stampPlace().isEmpty());
    QVERIFY(vm.stampRegion().isEmpty());
    QVERIFY(vm.stampDate().isEmpty());
    QVERIFY(vm.postcardCaption().isEmpty());
    QVERIFY(vm.ashoreRange().isEmpty());
    QVERIFY(vm.fixtureBanner().isEmpty());
    QVERIFY(vm.occasions());
    QCOMPARE(vm.occasions()->rowCount(), 0);
}

void TstTodayViewModel::occasionModelCarriesNamedRoles()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);

    QAbstractItemModel *model = vm.occasions();
    const QHash<int, QByteArray> roles = model->roleNames();
    const QList<QByteArray> expected{"time", "name", "note", "detail",
                                     "clock", "meridiem", "eyebrow", "critical",
                                     "timeColor", "nameColor", "meridiemColor"};
    for (const QByteArray &role : expected)
        QVERIFY2(roles.key(role, -1) >= 0, role.constData());
    QCOMPARE(roles.key("icon", -1), -1);
    QCOMPARE(roles.key("image", -1), -1);

    const QModelIndex first = model->index(0, 0);
    QCOMPARE(model->data(first, roles.key("time")).toString(), QStringLiteral("7:30 AM"));
    QCOMPARE(model->data(first, roles.key("name")).toString(), QStringLiteral("Breakfast"));
    QCOMPARE(model->data(first, roles.key("note")).toString(),
             QStringLiteral("Garden Cafe, deck 15"));
    QVERIFY(model->data(first, roles.key("detail")).toString().contains(QStringLiteral("Garden")));
}

void TstTodayViewModel::occasionModelCarriesTheDiaryRoles()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);

    QAbstractItemModel *model = vm.occasions();
    const QHash<int, QByteArray> roles = model->roleNames();
    const SkinTokens &tokens = SkinController::instance()->tokens();

    const QModelIndex first = model->index(0, 0);
    QCOMPARE(model->data(first, roles.key("clock")).toString(), QStringLiteral("7:30"));
    QCOMPARE(model->data(first, roles.key("meridiem")).toString(), QStringLiteral("am"));
    QVERIFY(model->data(first, roles.key("eyebrow")).toString().isEmpty());
    QCOMPARE(model->data(first, roles.key("critical")).toBool(), false);
    QCOMPARE(model->data(first, roles.key("timeColor")).value<QColor>(), tokens.navy);
    QCOMPARE(model->data(first, roles.key("nameColor")).value<QColor>(), tokens.ink);
    QCOMPARE(model->data(first, roles.key("meridiemColor")).value<QColor>(), tokens.muted);

    const QModelIndex ringed = model->index(3, 0);
    QCOMPARE(model->data(ringed, roles.key("clock")).toString(), QStringLiteral("3:40"));
    QCOMPARE(model->data(ringed, roles.key("meridiem")).toString(), QStringLiteral("pm"));
    QCOMPARE(model->data(ringed, roles.key("eyebrow")).toString(),
             QStringLiteral("DON'T MISS THE BOAT"));
    QCOMPARE(model->data(ringed, roles.key("critical")).toBool(), true);
    QCOMPARE(model->data(ringed, roles.key("timeColor")).value<QColor>(), tokens.penRed);
    QCOMPARE(model->data(ringed, roles.key("nameColor")).value<QColor>(), tokens.penRed);
}

void TstTodayViewModel::occasionModelRejectsBadIndexAndRole()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    QAbstractItemModel *model = vm.occasions();

    QVERIFY(!model->data(QModelIndex(), Qt::DisplayRole).isValid());
    QVERIFY(!model->data(model->index(99, 0), model->roleNames().key("time")).isValid());
    QVERIFY(!model->data(model->index(0, 0), Qt::DisplayRole).isValid());

    QStandardItemModel other;
    other.appendRow(new QStandardItem(QStringLiteral("x")));
    QVERIFY(!model->data(other.index(0, 0), model->roleNames().key("time")).isValid());
}

void TstTodayViewModel::occasionModelCountsNoChildRows()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);
    QAbstractItemModel *model = vm.occasions();
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);
}

void TstTodayViewModel::todayNotifiesWhenAttachedFixtureChanges()
{
    TodayViewModel vm(nullptr);
    vm.setFixture(&m_fixture);

    QSignalSpy journal(&vm, &TodayViewModel::journalChanged);
    QSignalSpy fixture(&vm, &TodayViewModel::fixtureChanged);
    QSignalSpy dateLabel(&vm, &TodayViewModel::dateLabelChanged);
    QSignalSpy occasions(&vm, &TodayViewModel::occasionsChanged);
    QSignalSpy detail(&vm, &TodayViewModel::detailChanged);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-today-trip-changed.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"shipShortName":"Prima","dayNumber":2,"dayCount":10})");
    f.close();
    QVERIFY(m_fixture.load(path));

    QCOMPARE(journal.count(), 1);
    QCOMPARE(fixture.count(), 1);
    QCOMPARE(dateLabel.count(), 1);
    QCOMPARE(occasions.count(), 1);
    QCOMPARE(detail.count(), 1);
    QCOMPARE(vm.journalLine(), QStringLiteral("Prima · day 2 of 10"));
    QFile::remove(path);
}

void TstTodayViewModel::setFixtureDisconnectsTheOldFixture()
{
    FixtureTrip other(nullptr);
    QVERIFY(other.load(QStringLiteral(TP_FIXTURE_JSON)));

    TodayViewModel today(nullptr);
    today.setFixture(&m_fixture);
    today.setFixture(&other);

    QSignalSpy todayJournal(&today, &TodayViewModel::journalChanged);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-old-fixture.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"shipShortName":"Prima"})");
    f.close();

    QVERIFY(m_fixture.load(path));
    QCOMPARE(todayJournal.count(), 0);

    QVERIFY(other.load(path));
    QCOMPARE(todayJournal.count(), 1);
    QFile::remove(path);
}

void TstTodayViewModel::fixtureBannerReadsTheLabel()
{
    TodayViewModel today(nullptr);
    today.setFixture(&m_fixture);
    QCOMPARE(today.fixtureBanner(), QStringLiteral("design fixture - not sync"));
}

void TstTodayViewModel::todayCloseLabelIsComposed()
{
    TodayViewModel vm(nullptr);
    QCOMPARE(vm.closeLabel(), QStringLiteral("Close"));
}

void TstTodayViewModel::toastStringsAreComposed()
{
    TodayViewModel vm(nullptr);
    QCOMPARE(vm.toastVoiceStart(), QStringLiteral("Recording voice (fixture)"));
    QCOMPARE(vm.toastVoiceSaved(), QStringLiteral("Voice note saved (fixture)"));
    QCOMPARE(vm.toastPhoto(), QStringLiteral("Photo (fixture)"));
    QCOMPARE(vm.toastVideo(), QStringLiteral("Video (fixture)"));
}

void TstTodayViewModel::singletonFactoryWiresTheFixture()
{
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    QCOMPARE(today->dateLabel(), QStringLiteral("Tuesday, September 29"));
    delete today;
}

QTEST_MAIN(TstTodayViewModel)
#include "tst_today_view_model.moc"
