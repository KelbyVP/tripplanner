// Brief 14 seam 5: the `checkins` descriptor run by AssetChannel. Fake
// transport only. No Network module on this binary, and no literal host of the
// production instance anywhere in this file.
//
// What this seam has to prove:
//   K15  check-ins are a DESCRIPTOR VALUE. There is no GroupChannel class, and
//        the four older descriptors keep a null group slot, so the group path
//        is inert for artwork, caption, day identity and occasions.
//   K16  the actor gate. A login that is the artwork-client service account, or
//        that has no `travelers` row, is FULLY idle: no days GET, no checkins
//        GET, no POST, no cache write, and `listed` stays unset.
//   K23  the store is exactly {listed, items:[raw rows]} at group/<userId>.json.
//   K25  ids resolve from the Brief 10 snapshot first and from the caption-style
//        days list second; unresolved ids refuse the tap rather than guessing.
//   K6   append-only. One pending create per user, the newest tap replaces the
//        one before it, and the tick is what sends it.
#include "TpNoModalDialogs.h"
#include "TpSegmentScript.h"

#include <QtTest>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "AssetChannel.h"
#include "AssetDescriptor.h"
#include "CheckinDescriptor.h"
#include "DayIdentityDescriptor.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "OccasionDescriptor.h"
#include "fake/FakeArtworkTransport.h"

class TstGroupChannel : public QObject
{
    Q_OBJECT

private slots:
    void theDescriptorIsAValueAndTheOthersCarryNoGroupOps();
    void theFeedUrlAsksForTwoHundredNewestFirstWithTheAuthorExpanded();

    void aTravelerListsTheDayThenTheFeed();
    void anEmptyDayListStopsBeforeTheFeed();
    void snapshotIdsSkipTheDayList();
    void twoAuthorsKeepTheLatestOfEach();
    void oneAuthorTwiceKeepsTheNewest();
    void aFatPageKeepsBothAuthors();
    void anEmptyTwoHundredIsListedAndPaintsNothing();
    void aFailedListKeepsThePreviousRowsAndTheStore();
    void aMissingDisplayNameOmitsThatAuthor();

    void anUnsetUrlMakesNoRequestAtAll();
    void theServiceLoginMakesNoRequestAndWritesNoCache();
    void anEmptyTravelerProbeIsIdleAndWritesNoCache();

    void unresolvedIdsRefuseTheTap();
    void anIdleActorRefusesTheTap();
    void aChannelWithNoGroupOpsRefusesTheTapOutright();
    void threeOfflineTapsSendOnePostCarryingTheLastStatus();
    void aSentPostClearsThePendingAndRelistsTheFeed();
    void aRefusedPostDropsThePending();
    void anUnreachableHostKeepsThePendingQueued();

    void theStoreHoldsOnlyListedAndRawItems();
    void aStoredFeedPaintsBeforeTheListComesBack();

    void aFailedLoginAsksNothingFurther();
    void anUnreachableProbeIsNotADenial();
    void aFailedDayLookupResolvesNothing();
    void aDayRowMissingItsTripResolvesNothing();
    void aRefreshWhileAPassIsInFlightIsDropped();
    void noDateAndNoIdsAsksForNoDayAtAll();
    void anUnwritableStoreFailsAndSaysSo();

    void theCreateBodyOmitsWhatItHasNot();
    void anEmptyLoginIsNotAPerson();
    void theStoreRefusesAnEmptyRootOrActor();
    void aMissingOrCorruptStoreIsAMiss();

    void anUnconfiguredBuildNeverTicks();
    void anArtworkChannelIsNotConfiguredAndAnIdleCheckinCannotRun();
    void aDeniedActorStillAnswersWithAnUnlistedFeed();
    void aDeniedActorStopsTheTick();
    void theRepositoryHandsOverTheSnapshotIdsAndNeverListsADay();
    void aRepositoryWithNoGroupChannelHasNoFeedAndRefusesEveryTap();
    void theRepositoryTickRelistsTheFeed();
    void theRepositoryRefusesAZeroInterval();
    void theRepositoryPassesTheTapStraightThrough();
};

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTravelersPath = QStringLiteral("/api/collections/travelers/records");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kCheckinsPath = QStringLiteral("/api/collections/checkins/records");
// A made-up host. The gate greps src/ for a scheme; a test file is where the
// stand-in belongs, and it is never the production instance.
const QString kHost = QStringLiteral("http://group-checkins.test");

const QString kTraveler = QStringLiteral("kelby@tripplanner.local");
const QString kService = QStringLiteral("artwork-client@tripplanner.local");

const QDate kHalifax(2026, 9, 28);
/// A fixed reading clock. GroupLine drops a row whose `created` falls on
/// another date, so a wall-clock `now` would make these cases flake for the one
/// run that straddles UTC midnight.
const QDateTime kNow(kHalifax, QTime(14, 47), QTimeZone::UTC);
const QString kDayId = QStringLiteral("day-03");
const QString kTripId = QStringLiteral("trip-1");
const QString kScope = QStringLiteral("scope-a");

void scriptReply(FakeArtworkTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

void scriptStatus(FakeArtworkTransport &fake, const QString &method, const QString &path,
                  int status)
{
    ArtworkReply reply;
    reply.status = status;
    reply.error = QStringLiteral("host unreachable");
    fake.script(method, path, reply);
}

void scriptAuthOk(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u-self\"}}"));
}

void scriptTravelerOk(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("GET"), kTravelersPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"tr-1\",\"user\":\"u-self\"}]}"));
}

void scriptDayOk(FakeArtworkTransport &fake)
{
    const QByteArray body = QStringLiteral(
                                "{\"items\":[{\"id\":\"%1\",\"trip\":\"%2\",\"scope\":\"%3\"}]}")
                                .arg(kDayId, kTripId, kScope)
                                .toUtf8();
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, body);
    TpSegmentScript::scriptNone(fake);
}

QJsonObject checkinRow(const QString &id, const QString &author, const QString &name,
                       const QString &status, const QString &created, int slack = -1)
{
    QJsonObject row;
    row.insert(QStringLiteral("id"), id);
    row.insert(QStringLiteral("created_by"), author);
    row.insert(QStringLiteral("status"), status);
    row.insert(QStringLiteral("created"), created);
    if (slack >= 0)
        row.insert(QStringLiteral("slack_minutes"), slack);
    if (!name.isEmpty()) {
        QJsonObject user;
        user.insert(QStringLiteral("display_name"), name);
        QJsonObject expand;
        expand.insert(QStringLiteral("created_by"), user);
        row.insert(QStringLiteral("expand"), expand);
    }
    return row;
}

QByteArray listBody(const QJsonArray &items)
{
    QJsonObject body;
    body.insert(QStringLiteral("items"), items);
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

void scriptFeed(FakeArtworkTransport &fake, const QJsonArray &items)
{
    scriptReply(fake, QStringLiteral("GET"), kCheckinsPath, 200, listBody(items));
}

/// A configured channel on the checkins descriptor, with a temp store root.
/// Nothing here starts a request: every case decides for itself when to ensure.
void configure(AssetChannel &channel, const QString &root,
               const QString &email = kTraveler)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(email);
    channel.setPassword(QStringLiteral("pw"));
    channel.setCacheRoot(root);
    channel.setGroupDate(kHalifax);
}

/// The whole chain, delivered leg by leg. Each reply issues the next request
/// while it is being handled, so one deliverAll per leg is what actually walks
/// auth -> travelers -> days -> checkins.
void deliver(FakeArtworkTransport &fake, int legs)
{
    for (int i = 0; i < legs; ++i)
        fake.deliverAll();
}

QString cachePath(const QString &root, const QString &userId)
{
    return QDir(root).filePath(userId + QStringLiteral(".json"));
}

/// Keyed on the LOGIN, not on the user id: a tap can land before the first auth
/// reply does, and a file named after an id nobody knows yet is a file that is
/// never written.
QString pendingPath(const QString &root, const QString &email)
{
    QString safe;
    for (const QChar ch : email.toLower())
        safe.append((ch.isLetterOrNumber() && ch.unicode() < 128) ? ch : QLatin1Char('-'));
    return QDir(root).filePath(safe + QStringLiteral(".pending.json"));
}

QJsonObject readJson(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

/// Status plus display name from the raw feed, not the Feature composer.
QStringList itemMarks(const GroupFeed &feed)
{
    QStringList out;
    for (const QJsonObject &item : feed.items) {
        const QString name = item.value(QStringLiteral("expand"))
                                 .toObject()
                                 .value(QStringLiteral("created_by"))
                                 .toObject()
                                 .value(QStringLiteral("display_name"))
                                 .toString();
        out.append(name + QLatin1Char(' ') + item.value(QStringLiteral("status")).toString());
    }
    return out;
}

/// A `created` stamp `minutesAgo` before `now`, spelled the way the wire spells
/// it: a space instead of the ISO T, milliseconds, and a trailing Z.
QString stamp(const QDateTime &now, int minutesAgo)
{
    return now.addSecs(-60 * minutesAgo)
        .toUTC()
        .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"))
        + QStringLiteral("Z");
}

} // namespace

void TstGroupChannel::theDescriptorIsAValueAndTheOthersCarryNoGroupOps()
{
    // K15. One channel class, five descriptors. The group path has to be inert
    // off its own descriptor, or a null slot becomes a crash on the artwork
    // path the first time a shared code path forgets to check.
    QCOMPARE(QString(kCheckinDescriptor.collection), QStringLiteral("checkins"));
    QVERIFY(kCheckinDescriptor.readOnly == false);
    QCOMPARE(kCheckinDescriptor.refreshMs, 15000);
    QVERIFY(kCheckinDescriptor.group.listUrl != nullptr);
    QVERIFY(kCheckinDescriptor.group.createUrl != nullptr);
    QVERIFY(kCheckinDescriptor.group.actorAllowed != nullptr);

    const AssetDescriptor *others[] = {&kArtworkDescriptor, &kCaptionDescriptor,
                                       &kDayIdentityDescriptor, &kOccasionDescriptor};
    for (const AssetDescriptor *descriptor : others) {
        QVERIFY2(descriptor->group.listUrl == nullptr, qPrintable(QString(descriptor->name)));
        QVERIFY2(descriptor->group.createUrl == nullptr, qPrintable(QString(descriptor->name)));
        QVERIFY2(descriptor->group.actorAllowed == nullptr,
                 qPrintable(QString(descriptor->name)));
    }

    // And the inert path is a no-op, not a null dereference.
    FakeArtworkTransport fake;
    AssetChannel artwork(fake, kArtworkDescriptor);
    QTemporaryDir dir;
    configure(artwork, dir.path());
    artwork.ensureGroup();
    artwork.refreshGroup();
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(!artwork.groupFeed().listedKnown);
}

void TstGroupChannel::theFeedUrlAsksForTwoHundredNewestFirstWithTheAuthorExpanded()
{
    // K6, K10, K23. 200 rows because four travelers tapping through an afternoon
    // outrun the default page of 30 and a dropped page drops an author entirely;
    // -created because latest-per-author is the rule; the author expanded
    // because the card paints a display name and never an id.
    const QUrl url = kCheckinDescriptor.group.listUrl(QUrl(kHost), kTripId);
    QCOMPARE(url.path(), kCheckinsPath);
    const QUrlQuery query(url);
    QCOMPARE(query.queryItemValue(QStringLiteral("perPage")), QStringLiteral("200"));
    QCOMPARE(query.queryItemValue(QStringLiteral("sort")), QStringLiteral("-created"));
    QCOMPARE(query.queryItemValue(QStringLiteral("expand")), QStringLiteral("created_by"));
    QCOMPARE(query.queryItemValue(QStringLiteral("filter")),
             QStringLiteral("trip = \"trip-1\""));

    // K25's fallback list, and the K16 probe, spelled once each.
    const QUrlQuery days(kCheckinDescriptor.group.dayByDateUrl(QUrl(kHost),
                                                              QStringLiteral("2026-09-28")));
    QCOMPARE(days.queryItemValue(QStringLiteral("filter")),
             QStringLiteral("date ~ \"2026-09-28\""));
    const QUrlQuery probe(kCheckinDescriptor.group.travelerProbeUrl(QUrl(kHost),
                                                                   QStringLiteral("u-self")));
    QCOMPARE(probe.queryItemValue(QStringLiteral("filter")),
             QStringLiteral("user = \"u-self\""));
}

void TstGroupChannel::aTravelerListsTheDayThenTheFeed()
{
    // K16 and K25 end to end: log in, prove the login is a traveler, resolve the
    // day the caption path resolves it, and only then ask for the feed.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptDayOk(fake);
    const QDateTime now = kNow;
    scriptFeed(fake, QJsonArray{checkinRow(QStringLiteral("c1"), QStringLiteral("u-jill"),
                                           QStringLiteral("Jill"),
                                           QStringLiteral("still_out"), stamp(now, 2), 20)});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kTravelersPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 1);
    QCOMPARE(channel.groupActorState(), QStringLiteral("allowed"));

    const GroupFeed feed = channel.groupFeed();
    QVERIFY(feed.listedKnown);
    QVERIFY(feed.listed);
    QCOMPARE(feed.items.size(), 1);
    QCOMPARE(feed.selfUserId, QStringLiteral("u-self"));
    QCOMPARE(itemMarks(feed), QStringList({QStringLiteral("Jill still_out")}));
}

void TstGroupChannel::anEmptyDayListStopsBeforeTheFeed()
{
    // K25. Nothing to file a check-in against, so nothing is asked for either:
    // an unresolved day is not a reason to list a trip that was never resolved.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    TpSegmentScript::scriptNone(fake);

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 0);
    QVERIFY(!channel.groupFeed().listedKnown);
}

void TstGroupChannel::snapshotIdsSkipTheDayList()
{
    // K25's first leg. DayTripRepository already holds the day, trip and scope
    // from Brief 10, so a second lookup would be a request asking a question
    // that is already answered - and the date filter it would use carries no
    // trip clause, which is how another trip's day gets picked up.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 1);
}

void TstGroupChannel::twoAuthorsKeepTheLatestOfEach()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    const QDateTime now = kNow;
    scriptFeed(fake, QJsonArray{
                         checkinRow(QStringLiteral("c1"), QStringLiteral("u-jill"),
                                    QStringLiteral("Jill"), QStringLiteral("at_pier"),
                                    stamp(now, 1), 60),
                         checkinRow(QStringLiteral("c2"), QStringLiteral("u-jill"),
                                    QStringLiteral("Jill"), QStringLiteral("still_out"),
                                    stamp(now, 30), 20),
                         checkinRow(QStringLiteral("c3"), QStringLiteral("u-clint"),
                                    QStringLiteral("Clint"), QStringLiteral("heading_back"),
                                    stamp(now, 3), 30),
                     });

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    QCOMPARE(itemMarks(channel.groupFeed()),
             (QStringList{QStringLiteral("Jill at_pier"),
                          QStringLiteral("Jill still_out"),
                          QStringLiteral("Clint heading_back")}));
}

void TstGroupChannel::oneAuthorTwiceKeepsTheNewest()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    const QDateTime now = kNow;
    scriptFeed(fake, QJsonArray{
                         checkinRow(QStringLiteral("c1"), QStringLiteral("u-jill"),
                                    QStringLiteral("Jill"), QStringLiteral("still_out"),
                                    stamp(now, 20), 20),
                         checkinRow(QStringLiteral("c2"), QStringLiteral("u-jill"),
                                    QStringLiteral("Jill"), QStringLiteral("heading_back"),
                                    stamp(now, 1), 20),
                     });

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    QCOMPARE(itemMarks(channel.groupFeed()),
             (QStringList{QStringLiteral("Jill still_out"),
                          QStringLiteral("Jill heading_back")}));
}

void TstGroupChannel::aFatPageKeepsBothAuthors()
{
    // Why perPage=200 rather than the default 30: forty of one author's taps in
    // front of one of another's must not push that author off the page. Sorted
    // -created the fat author's rows come first, so a short page loses Clint.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    const QDateTime now = kNow;
    QJsonArray items;
    for (int i = 0; i < 40; ++i) {
        items.append(checkinRow(QStringLiteral("c%1").arg(i, 3, 10, QLatin1Char('0')),
                                QStringLiteral("u-jill"), QStringLiteral("Jill"),
                                QStringLiteral("still_out"), stamp(now, i + 1), 20));
    }
    items.append(checkinRow(QStringLiteral("cz"), QStringLiteral("u-clint"),
                            QStringLiteral("Clint"), QStringLiteral("at_pier"),
                            stamp(now, 50), 60));
    scriptFeed(fake, items);

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    QCOMPARE(channel.groupFeed().items.size(), 41);
    QVERIFY(itemMarks(channel.groupFeed()).join(QLatin1Char('|')).contains(QStringLiteral("Clint")));
}

void TstGroupChannel::anEmptyTwoHundredIsListedAndPaintsNothing()
{
    // K11 rung 5 against rung 3. A 200 with no rows is an ANSWER - nobody has
    // shared - and it must be recorded as one, so the card stays empty rather
    // than falling back to two authored fixture names.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    const GroupFeed feed = channel.groupFeed();
    QVERIFY(feed.listedKnown);
    QVERIFY(feed.listed);
    QVERIFY(feed.items.isEmpty());
    QVERIFY(itemMarks(feed).isEmpty());
    QCOMPARE(readJson(cachePath(dir.path(), QStringLiteral("u-self")))
                 .value(QStringLiteral("listed"))
                 .toBool(),
             true);
}

void TstGroupChannel::aFailedListKeepsThePreviousRowsAndTheStore()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    const QDateTime now = kNow;
    scriptFeed(fake, QJsonArray{checkinRow(QStringLiteral("c1"), QStringLiteral("u-jill"),
                                           QStringLiteral("Jill"),
                                           QStringLiteral("at_pier"), stamp(now, 1), 60)});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);
    QCOMPARE(channel.groupFeed().items.size(), 1);

    scriptStatus(fake, QStringLiteral("GET"), kCheckinsPath, 0);
    channel.refreshGroup();
    deliver(fake, 2);

    const GroupFeed feed = channel.groupFeed();
    QVERIFY(feed.listed);
    QCOMPARE(feed.items.size(), 1);
    QCOMPARE(readJson(cachePath(dir.path(), QStringLiteral("u-self")))
                 .value(QStringLiteral("items"))
                 .toArray()
                 .size(),
             1);
}

void TstGroupChannel::aMissingDisplayNameOmitsThatAuthor()
{
    // The row reaches the feed - the channel stores what the server sent - and
    // the composer drops it, because a line with no nameable author is a report
    // about nobody.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    const QDateTime now = kNow;
    scriptFeed(fake, QJsonArray{
                         checkinRow(QStringLiteral("c1"), QStringLiteral("u-ghost"),
                                    QString(), QStringLiteral("still_out"), stamp(now, 1), 20),
                         checkinRow(QStringLiteral("c2"), QStringLiteral("u-jill"),
                                    QStringLiteral("Jill"), QStringLiteral("at_pier"),
                                    stamp(now, 1), 60),
                     });

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    QCOMPARE(channel.groupFeed().items.size(), 2);
    QVERIFY(itemMarks(channel.groupFeed()).contains(QStringLiteral("Jill at_pier")));
    QVERIFY(itemMarks(channel.groupFeed()).contains(QStringLiteral(" still_out")));
}

void TstGroupChannel::anUnsetUrlMakesNoRequestAtAll()
{
    FakeArtworkTransport fake;
    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    channel.setEmail(kTraveler);
    channel.setPassword(QStringLiteral("pw"));
    channel.setCacheRoot(dir.path());
    channel.setGroupDate(kHalifax);
    channel.ensureGroup();
    channel.refreshGroup();

    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(!channel.groupFeed().listedKnown);
    QVERIFY(QDir(dir.path()).entryList(QDir::Files).isEmpty());
}

void TstGroupChannel::theServiceLoginMakesNoRequestAndWritesNoCache()
{
    // K16. The artwork worker is a member of Scope A, so the server would serve
    // it every check-in in the party. Nothing on the box asks: the gate is read
    // off the login before a socket is opened, so a look-lock capture cannot
    // paint where four people are.
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path(), kService);
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    channel.refreshGroup();
    QCoreApplication::processEvents();

    QCOMPARE(fake.calls().size(), 0);
    QCOMPARE(channel.groupActorState(), QStringLiteral("denied"));
    QVERIFY(!channel.groupFeed().listedKnown);
    QVERIFY(QDir(dir.path()).entryList(QDir::Files).isEmpty());
}

void TstGroupChannel::anEmptyTravelerProbeIsIdleAndWritesNoCache()
{
    // K16's second half. A login with no `travelers` row is somebody's spare
    // account, not a person on the pier, and it is idle in exactly the same way.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTravelersPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    scriptDayOk(fake);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(fake.count(QStringLiteral("GET"), kTravelersPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 0);
    QCOMPARE(channel.groupActorState(), QStringLiteral("denied"));
    QVERIFY(!channel.groupFeed().listedKnown);
    QVERIFY(QDir(dir.path()).entryList(QDir::Files).isEmpty());

    // And it stays idle: a denied actor is not re-probed on every tick.
    channel.refreshGroup();
    deliver(fake, 2);
    QCOMPARE(fake.count(QStringLiteral("GET"), kTravelersPath), 1);
}

void TstGroupChannel::unresolvedIdsRefuseTheTap()
{
    // K25. Nothing legal to file the row against, so the tap is refused out
    // loud rather than posted somewhere plausible.
    FakeArtworkTransport fake;
    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());

    QCOMPARE(channel.shareCheckin(QStringLiteral("heading_back"), true, 25),
             QStringLiteral("no-day"));
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(!QFile::exists(pendingPath(dir.path(), kTraveler)));
}

void TstGroupChannel::anIdleActorRefusesTheTap()
{
    FakeArtworkTransport fake;
    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path(), kService);
    channel.setGroupIds(kTripId, kDayId, kScope);

    QCOMPARE(channel.shareCheckin(QStringLiteral("heading_back"), true, 25),
             QStringLiteral("denied"));
    QCOMPARE(channel.shareOutcome(), QStringLiteral("denied"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstGroupChannel::aChannelWithNoGroupOpsRefusesTheTapOutright()
{
    FakeArtworkTransport fake;
    QTemporaryDir dir;
    AssetChannel artwork(fake, kArtworkDescriptor);
    configure(artwork, dir.path());
    QCOMPARE(artwork.shareCheckin(QStringLiteral("at_pier"), false, 0),
             QStringLiteral("off"));

    // An unconfigured build is the same answer: there is nowhere to send it.
    AssetChannel idle(fake, kCheckinDescriptor);
    idle.setEmail(kTraveler);
    idle.setGroupIds(kTripId, kDayId, kScope);
    QCOMPARE(idle.shareCheckin(QStringLiteral("at_pier"), false, 0), QStringLiteral("off"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstGroupChannel::threeOfflineTapsSendOnePostCarryingTheLastStatus()
{
    // K6. The tap writes one pending create per user and the tick sends it, so
    // a traveler changing their mind twice with no signal does not append three
    // rows the moment the ship's wifi comes back - the newest tap is the one
    // that was true.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptReply(fake, QStringLiteral("POST"), kCheckinsPath, 200,
                QByteArrayLiteral("{\"id\":\"c9\"}"));
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);

    QCOMPARE(channel.shareCheckin(QStringLiteral("still_out"), true, 40),
             QStringLiteral("queued"));
    QCOMPARE(channel.shareCheckin(QStringLiteral("heading_back"), true, 25),
             QStringLiteral("queued"));
    QCOMPARE(channel.shareCheckin(QStringLiteral("at_pier"), false, 0),
             QStringLiteral("queued"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kCheckinsPath), 0);

    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(fake.count(QStringLiteral("POST"), kCheckinsPath), 1);
    QJsonObject sent;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("POST") && call.url.path() == kCheckinsPath)
            sent = QJsonDocument::fromJson(call.json).object();
    }
    QCOMPARE(sent.value(QStringLiteral("status")).toString(), QStringLiteral("at_pier"));
    QCOMPARE(sent.value(QStringLiteral("trip")).toString(), kTripId);
    QCOMPARE(sent.value(QStringLiteral("day")).toString(), kDayId);
    QCOMPARE(sent.value(QStringLiteral("scope")).toString(), kScope);
    // K8. The last tap had no leave-by answer, so no number is sent at all -
    // an absent slack must not arrive as a very tight zero.
    QVERIFY(!sent.contains(QStringLiteral("slack_minutes")));
}

void TstGroupChannel::aSentPostClearsThePendingAndRelistsTheFeed()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptReply(fake, QStringLiteral("POST"), kCheckinsPath, 200,
                QByteArrayLiteral("{\"id\":\"c9\"}"));
    const QDateTime now = kNow;
    scriptFeed(fake, QJsonArray{checkinRow(QStringLiteral("c9"), QStringLiteral("u-self"),
                                           QStringLiteral("Kelby"),
                                           QStringLiteral("heading_back"), stamp(now, 0), 25)});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.shareCheckin(QStringLiteral("heading_back"), true, 25);
    QVERIFY(QFile::exists(pendingPath(dir.path(), kTraveler)));

    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(channel.shareOutcome(), QStringLiteral("sent"));
    QVERIFY(!QFile::exists(pendingPath(dir.path(), kTraveler)));
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 1);
    const GroupFeed feed = channel.groupFeed();
    QVERIFY(feed.listed);
    // K13 through the channel: the POSTing login is the reader, so its own row
    // is the one that says You.
    QCOMPARE(itemMarks(feed), QStringList({QStringLiteral("Kelby heading_back")}));
    QCOMPARE(feed.selfUserId, QStringLiteral("u-self"));
    QCOMPARE(readJson(cachePath(dir.path(), QStringLiteral("u-self")))
                 .value(QStringLiteral("listed"))
                 .toBool(),
             true);
}

void TstGroupChannel::aRefusedPostDropsThePending()
{
    // A 400 is the server saying this row is not legal. Keeping it pending
    // would retry the same refusal every fifteen seconds for the rest of the
    // voyage, so the pending goes and the screen says the server refused.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptStatus(fake, QStringLiteral("POST"), kCheckinsPath, 400);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.shareCheckin(QStringLiteral("heading_back"), true, 25);
    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(channel.shareOutcome(), QStringLiteral("refused"));
    QVERIFY(!QFile::exists(pendingPath(dir.path(), kTraveler)));
    channel.refreshGroup();
    deliver(fake, 2);
    QCOMPARE(fake.count(QStringLiteral("POST"), kCheckinsPath), 1);
}

void TstGroupChannel::anUnreachableHostKeepsThePendingQueued()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptStatus(fake, QStringLiteral("POST"), kCheckinsPath, 0);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.shareCheckin(QStringLiteral("still_out"), true, 40);
    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(channel.shareOutcome(), QStringLiteral("queued"));
    QVERIFY(QFile::exists(pendingPath(dir.path(), kTraveler)));

    // And the next tick sends the same body again rather than losing it.
    scriptReply(fake, QStringLiteral("POST"), kCheckinsPath, 200,
                QByteArrayLiteral("{\"id\":\"c9\"}"));
    channel.refreshGroup();
    deliver(fake, 3);
    QCOMPARE(fake.count(QStringLiteral("POST"), kCheckinsPath), 2);
    QCOMPARE(channel.shareOutcome(), QStringLiteral("sent"));
}

void TstGroupChannel::theStoreHoldsOnlyListedAndRawItems()
{
    // K23. Two keys, and the items are the server's own objects. A painted line
    // must never reach the file, because a stored line is a string nobody
    // reviewed and the composer is the only author of one.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    const QDateTime now = kNow;
    scriptFeed(fake, QJsonArray{checkinRow(QStringLiteral("c1"), QStringLiteral("u-jill"),
                                           QStringLiteral("Jill"),
                                           QStringLiteral("at_pier"), stamp(now, 1), 60)});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    const QJsonObject store = readJson(cachePath(dir.path(), QStringLiteral("u-self")));
    QCOMPARE(store.keys(), QStringList({QStringLiteral("items"), QStringLiteral("listed")}));
    const QJsonArray items = store.value(QStringLiteral("items")).toArray();
    QCOMPARE(items.size(), 1);
    QVERIFY(!items.at(0).toObject().contains(QStringLiteral("line")));
    QVERIFY(!items.at(0).toObject().contains(QStringLiteral("dot")));
    QCOMPARE(items.at(0).toObject().value(QStringLiteral("status")).toString(),
             QStringLiteral("at_pier"));
}

void TstGroupChannel::aStoredFeedPaintsBeforeTheListComesBack()
{
    // K23 the other way. A process that has listed once keeps its answer across
    // a restart, so the card does not blink back to nothing - and, in a
    // configured build, never blinks back to the two authored fixture names.
    const QDateTime now = kNow;
    QTemporaryDir dir;
    QJsonObject store;
    store.insert(QStringLiteral("listed"), true);
    store.insert(QStringLiteral("items"),
                 QJsonArray{checkinRow(QStringLiteral("c1"), QStringLiteral("u-jill"),
                                       QStringLiteral("Jill"), QStringLiteral("still_out"),
                                       stamp(now, 2), 20)});
    QDir().mkpath(dir.path());
    QFile file(cachePath(dir.path(), QStringLiteral("u-self")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(store).toJson(QJsonDocument::Compact));
    file.close();

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptStatus(fake, QStringLiteral("GET"), kCheckinsPath, 0);

    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    const GroupFeed feed = channel.groupFeed();
    QVERIFY(feed.listed);
    QCOMPARE(itemMarks(feed), QStringList({QStringLiteral("Jill still_out")}));
}

namespace {

/// A live-calendar repository over a scripted day-identity channel, so the
/// repository cases exercise the same Brief 10 ids the app hands over.
QByteArray tripBody()
{
    return QByteArrayLiteral(
        "{\"id\":\"trip-1\",\"ship\":\"Escape\",\"start\":\"2026-09-26\","
        "\"end\":\"2026-10-12\"}");
}

QByteArray dayPageBody()
{
    return QStringLiteral(
               "{\"page\":1,\"totalPages\":1,\"items\":[{\"id\":\"%1\",\"date\":"
               "\"2026-09-28 00:00:00.000Z\",\"kind\":\"port\",\"place_name\":\"Halifax\","
               "\"country\":\"Canada\",\"scope\":\"%2\"}]}")
        .arg(kDayId, kScope)
        .toUtf8();
}

void scriptIdentity(FakeArtworkTransport &fake)
{
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/trips/records/trip-1"), 200, tripBody());
    scriptReply(fake, QStringLiteral("GET"), QStringLiteral("/api/collections/days/records"),
                200, dayPageBody());
    TpSegmentScript::scriptNone(fake);
}

} // namespace

void TstGroupChannel::aFailedLoginAsksNothingFurther()
{
    // A login that did not work is not a login that may not share. Nothing is
    // probed, nothing is listed, and the verdict stays unknown so the next tick
    // can try again rather than silencing the card for the voyage.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptStatus(fake, QStringLiteral("POST"), kAuthPath, 401);
    scriptTravelerOk(fake);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    QCOMPARE(fake.count(QStringLiteral("GET"), kTravelersPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 0);
    QCOMPARE(channel.groupActorState(), QStringLiteral("unknown"));
    QVERIFY(!channel.groupFeed().listedKnown);
}

void TstGroupChannel::anUnreachableProbeIsNotADenial()
{
    // K16. Unreachable and turned-down are different answers. A tunnel that
    // dropped for one tick must not read as "this login may not share", or the
    // card goes quiet for the rest of the afternoon.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptStatus(fake, QStringLiteral("GET"), kTravelersPath, 0);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    deliver(fake, 3);

    QCOMPARE(channel.groupActorState(), QStringLiteral("unknown"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 0);
    QVERIFY(channel.groupCanRun());

    scriptTravelerOk(fake);
    channel.refreshGroup();
    deliver(fake, 3);
    QCOMPARE(channel.groupActorState(), QStringLiteral("allowed"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 1);
}

void TstGroupChannel::aFailedDayLookupResolvesNothing()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptStatus(fake, QStringLiteral("GET"), kDaysPath, 0);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 0);
    QVERIFY(!channel.groupFeed().listedKnown);
}

void TstGroupChannel::aDayRowMissingItsTripResolvesNothing()
{
    // The trip and the scope are copied off the day, so a day that names
    // neither leaves the ids unresolved rather than half-resolved. Listing a
    // trip whose id is the empty string would ask the server for everything.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"day-03\"}]}"));
    TpSegmentScript::scriptNone(fake);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 0);
    QVERIFY(!channel.groupFeed().listedKnown);
    QCOMPARE(channel.shareCheckin(QStringLiteral("at_pier"), false, 0),
             QStringLiteral("no-day"));
}

void TstGroupChannel::aRefreshWhileAPassIsInFlightIsDropped()
{
    // One pass at a time. A tick that landed while the last one was still out
    // would stack a second login and a second list behind it.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    configure(channel, dir.path());
    channel.setGroupIds(kTripId, kDayId, kScope);
    channel.ensureGroup();
    channel.refreshGroup();
    channel.ensureGroup();
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

    deliver(fake, 3);
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 1);
}

void TstGroupChannel::noDateAndNoIdsAsksForNoDayAtAll()
{
    // K25's last leg. With neither the snapshot ids nor a visible date there is
    // no question to ask, so no day is looked up - a date filter built from an
    // empty string would match whatever the database happened to hold.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptDayOk(fake);
    scriptFeed(fake, QJsonArray{});

    QTemporaryDir dir;
    AssetChannel channel(fake, kCheckinDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(kTraveler);
    channel.setPassword(QStringLiteral("pw"));
    channel.setCacheRoot(dir.path());
    channel.ensureGroup();
    deliver(fake, 4);

    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 0);
    QVERIFY(!channel.groupFeed().listedKnown);
}

void TstGroupChannel::anUnwritableStoreFailsAndSaysSo()
{
    // A root that cannot be made is a failed write, not a silent one. The
    // channel keeps painting what it listed; it just has nothing to come back
    // to after a restart, and it says so rather than pretending it stored it.
    QTemporaryDir dir;
    const QString blocker = QDir(dir.path()).filePath(QStringLiteral("blocker"));
    QFile file(blocker);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArrayLiteral("not a directory"));
    file.close();

    const QString root = blocker + QStringLiteral("/store");
    const AssetGroupOps &ops = kCheckinDescriptor.group;
    QVERIFY(!ops.cacheWrite(root, QStringLiteral("u-self"), true, QJsonArray{}));
    QVERIFY(!ops.pendingWrite(root, kTraveler, QJsonObject{}));
}

void TstGroupChannel::theCreateBodyOmitsWhatItHasNot()
{
    // K5, K8. Five keys at most, and every one of them is absent when the fact
    // behind it is. There is no key that could carry a position, and no zero
    // standing in for a number nobody has.
    const QJsonObject full = kCheckinDescriptor.group.createBody(
        QStringLiteral("heading_back"), true, 25, kTripId, kDayId, kScope);
    QCOMPARE(full.keys(),
             QStringList({QStringLiteral("day"), QStringLiteral("scope"),
                          QStringLiteral("slack_minutes"), QStringLiteral("status"),
                          QStringLiteral("trip")}));
    QCOMPARE(full.value(QStringLiteral("slack_minutes")).toInt(), 25);

    const QJsonObject bare = kCheckinDescriptor.group.createBody(
        QStringLiteral("still_out"), false, 0, kTripId, QString(), QString());
    QCOMPARE(bare.keys(), QStringList({QStringLiteral("status"), QStringLiteral("trip")}));
    for (const QString &banned : {QStringLiteral("lat"), QStringLiteral("lon"),
                                  QStringLiteral("coords"), QStringLiteral("line")}) {
        QVERIFY2(!full.contains(banned), qPrintable(banned));
        QVERIFY2(!bare.contains(banned), qPrintable(banned));
    }
}

void TstGroupChannel::anEmptyLoginIsNotAPerson()
{
    // K16. AssetChannel falls back to the service account when no login was
    // configured, so treating an empty one as "some other person" would open
    // the gate for the very login it exists to close.
    QVERIFY(!kCheckinDescriptor.group.actorAllowed(QString()));
    QVERIFY(!kCheckinDescriptor.group.actorAllowed(QStringLiteral("   ")));
    QVERIFY(!kCheckinDescriptor.group.actorAllowed(kService));
    QVERIFY(!kCheckinDescriptor.group.actorAllowed(kService.toUpper()));
    QVERIFY(kCheckinDescriptor.group.actorAllowed(kTraveler));
}

void TstGroupChannel::theStoreRefusesAnEmptyRootOrActor()
{
    // An unset root is a MISS, never the working directory. A client that has
    // not been told where to keep its files does not pick somewhere.
    const AssetGroupOps &ops = kCheckinDescriptor.group;
    bool listed = false;
    QJsonArray items;
    QVERIFY(!ops.cacheRead(QString(), QStringLiteral("u-self"), &listed, &items));
    QVERIFY(!ops.cacheRead(QStringLiteral("."), QString(), &listed, &items));
    QVERIFY(!ops.cacheRead(QStringLiteral("."), QStringLiteral("u-self"), nullptr, &items));
    QVERIFY(!ops.cacheWrite(QString(), QStringLiteral("u-self"), true, QJsonArray{}));
    QVERIFY(!ops.cacheWrite(QStringLiteral("."), QString(), true, QJsonArray{}));

    QJsonObject body;
    QVERIFY(!ops.pendingRead(QString(), kTraveler, &body));
    QVERIFY(!ops.pendingRead(QStringLiteral("."), QString(), &body));
    QVERIFY(!ops.pendingRead(QStringLiteral("."), kTraveler, nullptr));
    QVERIFY(!ops.pendingWrite(QString(), kTraveler, QJsonObject{}));
    QVERIFY(!ops.pendingWrite(QStringLiteral("."), QString(), QJsonObject{}));
    ops.pendingClear(QString(), kTraveler);
    ops.pendingClear(QStringLiteral("."), QString());
}

void TstGroupChannel::aMissingOrCorruptStoreIsAMiss()
{
    QTemporaryDir dir;
    const AssetGroupOps &ops = kCheckinDescriptor.group;
    bool listed = false;
    QJsonArray items;
    QVERIFY(!ops.cacheRead(dir.path(), QStringLiteral("u-self"), &listed, &items));

    QFile corrupt(cachePath(dir.path(), QStringLiteral("u-self")));
    QVERIFY(corrupt.open(QIODevice::WriteOnly));
    corrupt.write(QByteArrayLiteral("{ not json"));
    corrupt.close();
    QVERIFY(!ops.cacheRead(dir.path(), QStringLiteral("u-self"), &listed, &items));

    // A store that answers the wrong shape is a miss too: `listed` has to be a
    // bool and `items` an array, or the file was written by something else.
    QVERIFY(ops.cacheWrite(dir.path(), QStringLiteral("u-self"), true, QJsonArray{}));
    QVERIFY(ops.cacheRead(dir.path(), QStringLiteral("u-self"), &listed, &items));
    QVERIFY(listed);
    QVERIFY(items.isEmpty());

    // A pending file with no status is not a tap anybody made.
    QVERIFY(ops.pendingWrite(dir.path(), kTraveler, QJsonObject{}));
    QJsonObject body;
    QVERIFY(!ops.pendingRead(dir.path(), kTraveler, &body));
    ops.pendingClear(dir.path(), kTraveler);
    QVERIFY(!QFile::exists(pendingPath(dir.path(), kTraveler)));
}

void TstGroupChannel::anUnconfiguredBuildNeverTicks()
{
    // K16 and K11 together. A look-lock box has no TP_URL, so the fifteen-second
    // clock must not be running at all - not merely running and reaching
    // nothing. A timer that ticks for the life of the process is a timer
    // somebody later gives work to.
    FakeArtworkTransport fake;
    FixtureRepository fixture(FixtureTrip::instance());
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel group(fake, kCheckinDescriptor);
    QTemporaryDir dir;
    group.setCacheRoot(dir.path());
    group.setEmail(kTraveler);

    DayTripRepository repo(&fixture, &identity, nullptr, &group);
    // And the feed is ABSENT, not merely unlisted. K11 puts "TP_URL empty"
    // above "listed unknown" for a reason: a wired but unpointed channel is
    // still a design fixture, and reporting it as a channel that has not
    // answered would take the two authored rows off every look-lock plate.
    QVERIFY(repo.hasGroupChannel());
    QVERIFY(!repo.groupFeed().has_value());
    QVERIFY(!repo.groupTickIsRunning());
    QCOMPARE(fake.calls().size(), 0);
}

void TstGroupChannel::anArtworkChannelIsNotConfiguredAndAnIdleCheckinCannotRun()
{
    // No group ops is not a configured group channel, and a check-in channel
    // with nowhere to send a request cannot run. Both stay off the wire.
    FakeArtworkTransport fake;
    QTemporaryDir dir;
    AssetChannel artwork(fake, kArtworkDescriptor);
    configure(artwork, dir.path());
    QVERIFY(!artwork.groupIsConfigured());
    QVERIFY(!artwork.groupCanRun());

    AssetChannel idle(fake, kCheckinDescriptor);
    idle.setEmail(kTraveler);
    QVERIFY(!idle.groupIsConfigured());
    QVERIFY(!idle.groupCanRun());
    QCOMPARE(fake.calls().size(), 0);
}

void TstGroupChannel::aDeniedActorStillAnswersWithAnUnlistedFeed()
{
    // The other side of that line, and K11 rung 4. A build POINTED at a server
    // is not a mockup, so a login the gate turns down paints nothing rather
    // than falling back to two authored names that would read as live.
    FakeArtworkTransport fake;
    FixtureRepository fixture(FixtureTrip::instance());
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel group(fake, kCheckinDescriptor);
    QTemporaryDir dir;
    configure(group, dir.path(), kService);

    DayTripRepository repo(&fixture, &identity, nullptr, &group);
    const std::optional<GroupFeed> feed = repo.groupFeed();
    QVERIFY(feed.has_value());
    QVERIFY(!feed->listedKnown);
    QVERIFY(!repo.groupTickIsRunning());
    QCOMPARE(fake.calls().size(), 0);
}

void TstGroupChannel::aDeniedActorStopsTheTick()
{
    // K16. The gate's verdict does not merely silence the requests; it stops
    // the clock behind them, so a login with no travelers row costs one probe
    // for the life of the process rather than four a minute for a voyage.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptIdentity(fake);
    scriptReply(fake, QStringLiteral("GET"), kTravelersPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));

    FixtureRepository fixture(FixtureTrip::instance());
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel group(fake, kCheckinDescriptor);
    QTemporaryDir dir;
    configure(group, dir.path());
    identity.setBaseUrl(kHost);
    identity.setEmail(kTraveler);
    identity.setPassword(QStringLiteral("pw"));
    identity.setTripId(kTripId);

    DayTripRepository repo(&fixture, &identity, nullptr, &group);
    QVERIFY(repo.groupFeed().has_value());
    QVERIFY(repo.groupTickIsRunning());
    QCOMPARE(repo.groupRefreshMs(), 15000);

    deliver(fake, 4);
    QCOMPARE(group.groupActorState(), QStringLiteral("denied"));
    QVERIFY(!repo.groupTickIsRunning());
}

void TstGroupChannel::theRepositoryHandsOverTheSnapshotIdsAndNeverListsADay()
{
    // K25's first leg through the repository that actually holds the ids. The
    // days list the day-identity channel makes is the calendar walk; the group
    // path adds none of its own, which is what keeps a date filter with no trip
    // clause off this seam entirely.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptIdentity(fake);
    scriptTravelerOk(fake);
    scriptFeed(fake, QJsonArray{});

    FixtureRepository fixture(FixtureTrip::instance());
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel group(fake, kCheckinDescriptor);
    QTemporaryDir dir;
    configure(group, dir.path());
    identity.setBaseUrl(kHost);
    identity.setEmail(kTraveler);
    identity.setPassword(QStringLiteral("pw"));
    identity.setTripId(kTripId);

    DayTripRepository repo(&fixture, &identity, nullptr, &group);
    repo.refresh();
    deliver(fake, 7); // +1: the K-12 segment list
    QCOMPARE(repo.source(), Source::Live);

    const int daysBefore = fake.count(QStringLiteral("GET"), kDaysPath);
    QVERIFY(repo.groupFeed().has_value());
    repo.groupFeed();
    deliver(fake, 4);

    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), daysBefore);
    QCOMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 1);
    QVERIFY(repo.groupFeed()->listed);
}

void TstGroupChannel::aRepositoryWithNoGroupChannelHasNoFeedAndRefusesEveryTap()
{
    // K11 rung 2 at the seam. Absent is not "nobody has shared", so Leave-by
    // may still paint the authored rows - and a tap still says something.
    FakeArtworkTransport fake;
    FixtureRepository fixture(FixtureTrip::instance());
    AssetChannel identity(fake, kDayIdentityDescriptor);
    DayTripRepository repo(&fixture, &identity);

    QVERIFY(!repo.groupFeed().has_value());
    QVERIFY(repo.shareOutcome().isEmpty());
    repo.shareCheckin(QStringLiteral("at_pier"), std::nullopt);
    QCOMPARE(repo.shareOutcome(), QStringLiteral("off"));
    QCOMPARE(fake.calls().size(), 0);

    QVERIFY(!fixture.groupFeed().has_value());
    fixture.shareCheckin(QStringLiteral("still_out"), std::optional<int>(20));
    QCOMPARE(fixture.shareOutcome(), QStringLiteral("off"));
}

void TstGroupChannel::theRepositoryTickRelistsTheFeed()
{
    // K16's clock, driven for real rather than asserted about. The tick is the
    // only thing that re-lists the feed and the only thing that sends a queued
    // tap, so a repository that starts it and never fires it is untested.
    // The identity channel stays unconfigured, so the repository is on the
    // fixture calendar and the ids it hands over are empty - which is the K25
    // fallback leg, resolved off the day list, running through the repository.
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptTravelerOk(fake);
    scriptDayOk(fake);
    scriptFeed(fake, QJsonArray{});

    FixtureRepository fixture(FixtureTrip::instance());
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel group(fake, kCheckinDescriptor);
    QTemporaryDir dir;
    configure(group, dir.path());

    DayTripRepository repo(&fixture, &identity, nullptr, &group);
    QVERIFY(repo.groupFeed().has_value());
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kCheckinsPath), 1);
    QVERIFY(repo.groupTickIsRunning());

    repo.setGroupRefreshMs(1);
    QCOMPARE(repo.groupRefreshMs(), 1);
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kCheckinsPath) >= 2);
}

void TstGroupChannel::theRepositoryRefusesAZeroInterval()
{
    // A zero interval is a busy loop, not a faster card.
    FakeArtworkTransport fake;
    FixtureRepository fixture(FixtureTrip::instance());
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel group(fake, kCheckinDescriptor);
    QTemporaryDir dir;
    configure(group, dir.path());

    DayTripRepository repo(&fixture, &identity, nullptr, &group);
    QCOMPARE(repo.groupRefreshMs(), 15000);
    repo.setGroupRefreshMs(0);
    QCOMPARE(repo.groupRefreshMs(), 15000);
    repo.setGroupRefreshMs(-1);
    QCOMPARE(repo.groupRefreshMs(), 15000);

    // And a repository with no group channel answers the descriptor default
    // rather than a zero nobody set.
    DayTripRepository bare(&fixture, &identity);
    QCOMPARE(bare.groupRefreshMs(), 15000);
    bare.setGroupRefreshMs(5000);
    QCOMPARE(bare.groupRefreshMs(), 5000);
    QVERIFY(!bare.groupTickIsRunning());
}

void TstGroupChannel::theRepositoryPassesTheTapStraightThrough()
{
    // K25 through the seam Leave-by actually uses. The repository adds the ids
    // it already holds and nothing else; the channel owns the rest.
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptIdentity(fake);
    scriptTravelerOk(fake);
    scriptReply(fake, QStringLiteral("POST"), kCheckinsPath, 200,
                QByteArrayLiteral("{\"id\":\"c9\"}"));
    scriptFeed(fake, QJsonArray{});

    FixtureRepository fixture(FixtureTrip::instance());
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel group(fake, kCheckinDescriptor);
    QTemporaryDir dir;
    configure(group, dir.path());
    identity.setBaseUrl(kHost);
    identity.setEmail(kTraveler);
    identity.setPassword(QStringLiteral("pw"));
    identity.setTripId(kTripId);

    DayTripRepository repo(&fixture, &identity, nullptr, &group);
    repo.refresh();
    deliver(fake, 7); // +1: the K-12 segment list
    QCOMPARE(repo.source(), Source::Live);

    repo.shareCheckin(QStringLiteral("heading_back"), std::optional<int>(25));
    QCOMPARE(repo.shareOutcome(), QStringLiteral("queued"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kCheckinsPath), 0);

    repo.groupFeed();
    deliver(fake, 4);
    QCOMPARE(fake.count(QStringLiteral("POST"), kCheckinsPath), 1);
    QCOMPARE(repo.shareOutcome(), QStringLiteral("sent"));

    QJsonObject sent;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("POST") && call.url.path() == kCheckinsPath)
            sent = QJsonDocument::fromJson(call.json).object();
    }
    QCOMPARE(sent.value(QStringLiteral("trip")).toString(), kTripId);
    QCOMPARE(sent.value(QStringLiteral("day")).toString(), kDayId);
    QCOMPARE(sent.value(QStringLiteral("scope")).toString(), kScope);
    QCOMPARE(sent.value(QStringLiteral("slack_minutes")).toInt(), 25);
}

QTEST_MAIN(TstGroupChannel)

#include "tst_group_channel.moc"
