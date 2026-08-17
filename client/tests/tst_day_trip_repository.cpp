// Seam 4: DayTripRepository source order, pager, last-good. Fake transport.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "AssetChannel.h"
#include "DayIdentityCache.h"
#include "DayIdentityDescriptor.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "fake/FakeAssetTransport.h"

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kHost = QStringLiteral("http://artwork-channel.test");

struct DayDef {
    const char *date;
    const char *kind;
    const char *port;
    const char *country;
};

const DayDef kEscapeDays[] = {
    {"2026-09-26", "embark", "New York", "USA"},
    {"2026-09-27", "sea", "Atlantic", ""},
    {"2026-09-28", "port", "Halifax", "Canada"},
    {"2026-09-29", "port", "Sydney NS", "Canada"},
    {"2026-09-30", "sea", "Atlantic crossing", ""},
    {"2026-10-01", "sea", "Atlantic crossing", ""},
    {"2026-10-02", "sea", "Atlantic crossing", ""},
    {"2026-10-03", "sea", "Atlantic crossing", ""},
    {"2026-10-04", "port", "Ponta Delgada", "Portugal"},
    {"2026-10-05", "sea", "", ""},
    {"2026-10-06", "port", "Madeira", "Portugal"},
    {"2026-10-07", "port", "Gibraltar", "UK territory"},
    {"2026-10-08", "port", "Motril", "Spain"},
    {"2026-10-09", "port", "Melilla", "Spain"},
    {"2026-10-10", "port", "Ibiza", "Spain"},
    {"2026-10-11", "port", "Palma de Mallorca", "Spain"},
    {"2026-10-12", "disembark", "Barcelona", "Spain"},
};

QJsonObject tripObject()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip1"));
    trip.insert(QStringLiteral("name"), QStringLiteral("Norwegian Escape - New York to Barcelona"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    return trip;
}

QJsonArray escapeDayItems()
{
    QJsonArray items;
    for (const DayDef &def : kEscapeDays) {
        QJsonObject day;
        day.insert(QStringLiteral("id"), QStringLiteral("d-") + QLatin1String(def.date));
        day.insert(QStringLiteral("date"), QLatin1String(def.date));
        day.insert(QStringLiteral("kind"), QLatin1String(def.kind));
        day.insert(QStringLiteral("port_name"), QLatin1String(def.port));
        day.insert(QStringLiteral("country"), QLatin1String(def.country));
        day.insert(QStringLiteral("scope"), QStringLiteral("esc-scope"));
        day.insert(QStringLiteral("ship_time_offset_min"),
                   QLatin1String(def.date) == QLatin1String("2026-09-28") ? 360 : 0);
        items.append(day);
    }
    return items;
}

QByteArray listBody(const QJsonArray &items)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("items"), items);
    obj.insert(QStringLiteral("page"), 1);
    obj.insert(QStringLiteral("perPage"), 50);
    obj.insert(QStringLiteral("totalPages"), 1);
    obj.insert(QStringLiteral("totalItems"), items.size());
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

void scriptReply(FakeAssetTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

void scriptHappyPath(FakeAssetTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
    QJsonArray trips;
    trips.append(tripObject());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
}

void settle(AssetChannel &channel)
{
    for (int i = 0; i < 400 && channel.hasInFlightRequest(); ++i)
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

DayIdentitySnapshot escapeSnapshot()
{
    DayIdentitySnapshot snap;
    snap.trip.id = QStringLiteral("trip1");
    snap.trip.name = QStringLiteral("Norwegian Escape - New York to Barcelona");
    snap.trip.ship = QStringLiteral("Norwegian Escape");
    snap.trip.reservation = QStringLiteral("65851725");
    snap.trip.start = QDate(2026, 9, 26);
    snap.trip.end = QDate(2026, 10, 12);
    snap.trip.dayCount = 17;
    snap.liveDate = QDate(2026, 9, 28);
    for (const DayDef &def : kEscapeDays) {
        DayIdentityRow row;
        row.id = QStringLiteral("d-") + QLatin1String(def.date);
        row.date = QDate::fromString(QLatin1String(def.date), Qt::ISODate);
        row.kind = QString::fromLatin1(def.kind);
        row.portName = QString::fromLatin1(def.port);
        row.country = QString::fromLatin1(def.country);
        row.scope = QStringLiteral("esc-scope");
        row.shipTimeOffsetMin = (row.date == QDate(2026, 9, 28)) ? 360 : 0;
        snap.days.push_back(row);
    }
    return snap;
}

} // namespace

class TstDayTripRepository : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void idleServesFixtureNoHttpNoCacheRead();
    void configuredFetchServesLiveHalifax();
    void lastGoodPaintsBeforeReply();
    void failedKeepsLastGood();
    void offlineKeepsLastGood();
    void empty200DoesNotOverwrite();
    void pagerWalksListWithZeroHttp();
    void selectDateKeepsAfterRefresh();
    void selectDateGoneJumpsToLiveDate();
    void liveDateOverrideWins();
    void duplicateRefreshWhileInFlightDrops();
    void readyReadSendsZeroExtraHttp();
    void enqueueRefuses();
    void lastErrorEmptyUnlessFailed();
    void idlePagerUsesFixture();
    void overlaySelectMissAndBounds();
    void settersForwardAndCacheRootReloads();
    void emptyUrlAfterLiveGoesIdle();
    void asOfAndChecklistFlags();
    void nullChannelStaysFixture();
    void failedWithoutLastGoodUsesFixture();
    void refreshWhenIdleStaysIdle();
    void selectDateSameDateDoesNotFetch();
    void setTripIdAfterReadyRefetches();
    void setLiveDateOverrideAfterReady();
    void emptyPasswordAfterLiveGoesIdle();
    void nullFixtureHasNoVisibleDay();
    void nullFixtureLastGoodUsesOverlayLiveDate();
    void secondConfigAfterReadySkipsFetch();
    void channelIdleWhileConfiguredResets();
    void reconfigureAfterIdleFetchesAgain();
    void lastGoodLoadEmitsChanged();
    void liveDateOverrideEmitsWhenLiveDayChanges();
    void liveDateOverrideSameDateDoesNotEmit();

private:
    FixtureTrip m_fixture{nullptr};
};

void TstDayTripRepository::init()
{
    QVERIFY(m_fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
}

void TstDayTripRepository::idleServesFixtureNoHttpNoCacheRead()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(DayIdentityCache(tmp.path()).write(escapeSnapshot()));

    FakeAssetTransport fake;
    scriptHappyPath(fake);
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());

    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.state(), SyncState::Idle);
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.snapshot().visible.shipShortName, QStringLiteral("Escape"));
    QCOMPARE(repo.snapshot().visible.label, QStringLiteral("design fixture - not sync"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayTripRepository::configuredFetchServesLiveHalifax()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    settle(channel);

    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.source(), Source::Live);
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(repo.visibleDay()->country, QStringLiteral("Canada"));
    QCOMPARE(repo.visibleDay()->shipTimeOffsetMin, 360);
    QCOMPARE(repo.snapshot().visible.portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(repo.snapshot().visible.shipShortName, QStringLiteral("Norwegian Escape"));
    QCOMPARE(repo.snapshot().visible.dayNumber, 3);
    QCOMPARE(repo.snapshot().visible.dayCount, 17);
    QVERIFY(repo.snapshot().visible.label.isEmpty());
    QVERIFY(repo.snapshot().isLiveDay);
}

void TstDayTripRepository::lastGoodPaintsBeforeReply()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(DayIdentityCache(tmp.path()).write(escapeSnapshot()));

    FakeAssetTransport fake;
    scriptHappyPath(fake);
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));

    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(repo.state(), SyncState::Checking);
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(repo.snapshot().visible.shipShortName, QStringLiteral("Norwegian Escape"));
    QVERIFY(repo.snapshot().visible.label.isEmpty());
    QVERIFY(channel.hasInFlightRequest());

    settle(channel);
    QCOMPARE(repo.source(), Source::Live);
    QCOMPARE(repo.state(), SyncState::Ready);
}

void TstDayTripRepository::failedKeepsLastGood()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(DayIdentityCache(tmp.path()).write(escapeSnapshot()));

    FakeAssetTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"no\"}"));
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);

    QCOMPARE(repo.state(), SyncState::Failed);
    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(repo.lastError().code, QStringLiteral("login failed"));
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(repo.snapshot().visible.shipShortName, QStringLiteral("Norwegian Escape"));
}

void TstDayTripRepository::offlineKeepsLastGood()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(DayIdentityCache(tmp.path()).write(escapeSnapshot()));

    FakeAssetTransport fake;
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("POST"), kAuthPath, down);
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);

    QCOMPARE(repo.state(), SyncState::Offline);
    QCOMPARE(repo.source(), Source::LastGood);
    QVERIFY(repo.lastError().code.isEmpty());
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
}

void TstDayTripRepository::empty200DoesNotOverwrite()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(DayIdentityCache(tmp.path()).write(escapeSnapshot()));

    FakeAssetTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
    QJsonArray trips;
    trips.append(tripObject());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(QJsonArray()));
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);

    QCOMPARE(repo.state(), SyncState::Failed);
    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(repo.lastError().code, QStringLiteral("empty days"));
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(repo.visibleDay()->shipTimeOffsetMin, 360);

    DayIdentitySnapshot disk;
    QVERIFY(DayIdentityCache(tmp.path()).read(&disk));
    QCOMPARE(disk.days.size(), 17);
}

void TstDayTripRepository::pagerWalksListWithZeroHttp()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    settle(channel);
    const int n = fake.calls().size();
    QVERIFY(n > 0);

    QVERIFY(repo.selectNextDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 29));
    QVERIFY(!repo.snapshot().isLiveDay);
    QVERIFY(repo.selectPrevDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QVERIFY(repo.selectDate(QDate(2026, 9, 26)));
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 26));
    QVERIFY(repo.selectLiveDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QCOMPARE(fake.calls().size(), n);
}

void TstDayTripRepository::selectDateKeepsAfterRefresh()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    settle(channel);
    QVERIFY(repo.selectDate(QDate(2026, 9, 29)));
    repo.refresh();
    settle(channel);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 29));
}

void TstDayTripRepository::selectDateGoneJumpsToLiveDate()
{
    FakeAssetTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
    QJsonArray trips;
    trips.append(tripObject());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(trips));
    ArtworkReply full;
    full.status = 200;
    full.body = listBody(escapeDayItems());
    QJsonArray kept;
    for (const QJsonValue &value : escapeDayItems()) {
        if (value.toObject().value(QStringLiteral("date")).toString()
            != QLatin1String("2026-10-05"))
            kept.append(value);
    }
    ArtworkReply shorter;
    shorter.status = 200;
    shorter.body = listBody(kept);
    fake.scriptOnce(QStringLiteral("GET"), kDaysPath, full);
    fake.scriptOnce(QStringLiteral("GET"), kDaysPath, shorter);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    settle(channel);
    QVERIFY(repo.selectDate(QDate(2026, 10, 5)));
    repo.refresh();
    settle(channel);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
}

void TstDayTripRepository::liveDateOverrideWins()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.setLiveDateOverride(QDate(2026, 9, 26));
    settle(channel);
    // K15: fixture Halifax is still in the list, so the selected date stays.
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QVERIFY(!repo.snapshot().isLiveDay);
    QVERIFY(repo.selectLiveDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 26));
    QVERIFY(repo.snapshot().isLiveDay);
    QVERIFY(!repo.snapshot().canGoPrev);
    QVERIFY(repo.snapshot().canGoNext);
}

void TstDayTripRepository::duplicateRefreshWhileInFlightDrops()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    const int n = fake.calls().size();
    QVERIFY(n >= 1);
    repo.refresh();
    QCOMPARE(fake.calls().size(), n);
    settle(channel);
    QCOMPARE(repo.state(), SyncState::Ready);
}

void TstDayTripRepository::readyReadSendsZeroExtraHttp()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    const int n = fake.calls().size();
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.snapshot().days.size(), 17);
    (void)repo.occasions();
    QCOMPARE(fake.calls().size(), n);
}

void TstDayTripRepository::enqueueRefuses()
{
    FakeAssetTransport fake;
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayTripRepository repo(&fixture, &channel, tmp.path());
    FieldWrite write;
    write.collection = QStringLiteral("days");
    QCOMPARE(repo.enqueue(write), QString());
    QVERIFY(repo.pending().isEmpty());
    QVERIFY(!repo.canEditChecklist());
}

void TstDayTripRepository::lastErrorEmptyUnlessFailed()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    QVERIFY(repo.lastError().code.isEmpty());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.lastError().code.isEmpty());
}

void TstDayTripRepository::idlePagerUsesFixture()
{
    FakeAssetTransport fake;
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayTripRepository repo(&fixture, &channel, tmp.path());
    QVERIFY(repo.selectNextDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 29));
    QVERIFY(repo.selectPrevDay());
    QVERIFY(repo.selectDate(QDate(2026, 9, 26)));
    QVERIFY(repo.selectLiveDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QVERIFY(!repo.selectDate(QDate(1999, 1, 1)));
    QVERIFY(!repo.selectDate(QDate()));
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayTripRepository::overlaySelectMissAndBounds()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.setLiveDateOverride(QDate(2026, 9, 26));
    settle(channel);
    QVERIFY(repo.selectDate(QDate(2026, 9, 26)));
    QVERIFY(!repo.selectPrevDay());
    QVERIFY(!repo.selectDate(QDate(1999, 1, 1)));
    QVERIFY(repo.selectDate(QDate(2026, 10, 12)));
    QVERIFY(!repo.selectNextDay());
    QVERIFY(repo.selectLiveDay());
    QVERIFY(!repo.selectLiveDay());
}

void TstDayTripRepository::settersForwardAndCacheRootReloads()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    repo.setReservation(QStringLiteral("65851725"));
    repo.setTripId(QString());
    repo.setCacheRoot(tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    QCOMPARE(repo.state(), SyncState::Ready);
    repo.setReservation(QStringLiteral("65851725"));
    settle(channel);
    QCOMPARE(repo.state(), SyncState::Ready);
}

void TstDayTripRepository::emptyUrlAfterLiveGoesIdle()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    QCOMPARE(repo.source(), Source::Live);
    repo.setBaseUrl(QString());
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.snapshot().visible.shipShortName, QStringLiteral("Escape"));
}

void TstDayTripRepository::asOfAndChecklistFlags()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    QVERIFY(!repo.asOf().isValid());
    QVERIFY(repo.isChecklistMember());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    QVERIFY(repo.asOf().isValid());
    QVERIFY(repo.isChecklistMember());
}

void TstDayTripRepository::nullChannelStaysFixture()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, nullptr, tmp.path());
    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.state(), SyncState::Idle);
    repo.refresh();
    QCOMPARE(repo.source(), Source::Fixture);
    QVERIFY(repo.visibleDay());
}

void TstDayTripRepository::failedWithoutLastGoodUsesFixture()
{
    FakeAssetTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"no\"}"));
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    QCOMPARE(repo.state(), SyncState::Failed);
    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.lastError().code, QStringLiteral("login failed"));
    QCOMPARE(repo.snapshot().visible.shipShortName, QStringLiteral("Escape"));
}

void TstDayTripRepository::refreshWhenIdleStaysIdle()
{
    FakeAssetTransport fake;
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.refresh();
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayTripRepository::selectDateSameDateDoesNotFetch()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    const int n = fake.calls().size();
    QVERIFY(repo.selectDate(repo.visibleDay()->date));
    QCOMPARE(fake.calls().size(), n);
}

void TstDayTripRepository::setTripIdAfterReadyRefetches()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/trips/records/trip1"), 200,
                QJsonDocument(tripObject()).toJson(QJsonDocument::Compact));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    const int n = fake.calls().size();
    repo.setTripId(QStringLiteral("trip1"));
    settle(channel);
    QVERIFY(fake.calls().size() > n);
    QCOMPARE(repo.state(), SyncState::Ready);
}

void TstDayTripRepository::setLiveDateOverrideAfterReady()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    repo.setLiveDateOverride(QDate(2026, 9, 26));
    settle(channel);
    QVERIFY(repo.selectLiveDay() || repo.visibleDay()->date == QDate(2026, 9, 26));
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 26));
}

void TstDayTripRepository::nullFixtureHasNoVisibleDay()
{
    FakeAssetTransport fake;
    AssetChannel channel(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayTripRepository repo(nullptr, &channel, tmp.path());
    QVERIFY(!repo.visibleDay());
    QVERIFY(!repo.isChecklistMember());
    QVERIFY(!repo.selectNextDay());
    QVERIFY(!repo.selectPrevDay());
    QVERIFY(!repo.selectLiveDay());
    QVERIFY(!repo.selectDate(QDate(2026, 9, 28)));
}

void TstDayTripRepository::nullFixtureLastGoodUsesOverlayLiveDate()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(DayIdentityCache(tmp.path()).write(escapeSnapshot()));
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    AssetChannel channel(fake);
    DayTripRepository repo(nullptr, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    QCOMPARE(repo.source(), Source::LastGood);
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    settle(channel);
    QCOMPARE(repo.state(), SyncState::Ready);
}

void TstDayTripRepository::secondConfigAfterReadySkipsFetch()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    const int n = fake.calls().size();
    repo.setPassword(QStringLiteral("secret"));
    QCOMPARE(fake.calls().size(), n);
    QCOMPARE(repo.state(), SyncState::Ready);
}

void TstDayTripRepository::channelIdleWhileConfiguredResets()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    QCOMPARE(repo.source(), Source::Live);
    channel.setBaseUrl(QString());
    channel.setPassword(QString());
    channel.ensure(dayIdentityDescriptor());
    for (int i = 0; i < 20; ++i)
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(repo.source(), Source::Fixture);
}

void TstDayTripRepository::emptyPasswordAfterLiveGoesIdle()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    settle(channel);
    QCOMPARE(repo.source(), Source::Live);
    repo.setPassword(QString());
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(repo.source(), Source::Fixture);
}

void TstDayTripRepository::reconfigureAfterIdleFetchesAgain()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    settle(channel);
    QCOMPARE(repo.source(), Source::Live);
    const int afterLive = fake.calls().size();
    QVERIFY(afterLive > 0);

    repo.setBaseUrl(QString());
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(repo.source(), Source::Fixture);

    repo.setBaseUrl(kHost);
    settle(channel);
    QCOMPARE(repo.source(), Source::Live);
    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(fake.calls().size() > afterLive);

    const int afterReconfig = fake.calls().size();
    repo.refresh();
    settle(channel);
    QVERIFY(fake.calls().size() > afterReconfig);
    QCOMPARE(repo.source(), Source::Live);
}

void TstDayTripRepository::lastGoodLoadEmitsChanged()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(DayIdentityCache(tmp.path()).write(escapeSnapshot()));

    FakeAssetTransport fake;
    scriptHappyPath(fake);
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    repo.setBaseUrl(kHost);

    int n = 0;
    QObject::connect(&repo.notifier(), &TripRepositorySignals::changed, [&n] { ++n; });
    repo.setPassword(QStringLiteral("secret"));
    QVERIFY(n > 0);
    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
    QVERIFY(channel.hasInFlightRequest());
}

void TstDayTripRepository::liveDateOverrideEmitsWhenLiveDayChanges()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    settle(channel);
    QVERIFY(repo.snapshot().isLiveDay);

    int n = 0;
    QObject::connect(&repo.notifier(), &TripRepositorySignals::changed, [&n] { ++n; });
    repo.setLiveDateOverride(QDate(2026, 9, 26));
    QVERIFY(n > 0);
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QVERIFY(!repo.snapshot().isLiveDay);
    QCOMPARE(repo.snapshot().visible.liveDate, QDate(2026, 9, 26));
}

void TstDayTripRepository::liveDateOverrideSameDateDoesNotEmit()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake);
    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &channel, tmp.path());
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    settle(channel);

    int n = 0;
    QObject::connect(&repo.notifier(), &TripRepositorySignals::changed, [&n] { ++n; });
    repo.setLiveDateOverride(QDate(2026, 9, 28));
    QCOMPARE(n, 0);
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QVERIFY(repo.snapshot().isLiveDay);
}

QTEST_MAIN(TstDayTripRepository)
#include "tst_day_trip_repository.moc"
