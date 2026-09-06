// Defect D-16, the half that decides whether the fix exists in production.
//
// A channel joins a login it did not start only when something put it on the
// same pool. ArtworkSession is the only thing that does, so an unwired session
// leaves seven private logins and the coalescing that
// tst_asset_channel_token.cpp proves would never run outside a test - the
// "authored, and nothing imported it" shape this repository has paid for twice
// (gap C46, and the shared asset-lease engine nothing called).
//
// The pool's own rule is here too: one entry per identity, keyed by host AND
// credentials. Packing and memories sign in as other travelers (Brief 17 K4,
// Brief 18) and `checkinActorAllowed` reads the email off the login, so a
// channel riding another channel's token would act as the wrong person. That is
// the scope-crossing accident docs/access-control-contract.md exists to stop,
// and no amount of saved requests buys it.

#include "TpNoModalDialogs.h"

#include "fake/FakeArtworkTransport.h"

#include <QtTest>

#include "ArtworkSession.h"
#include "AssetChannel.h"
#include "AssetDescriptor.h"
#include "AssetLoginPool.h"
#include "CheckinDescriptor.h"
#include "DayIdentityDescriptor.h"
#include "MemoriesDescriptor.h"
#include "OccasionDescriptor.h"
#include "PackingDescriptor.h"

#include <QSet>
#include <QVector>

namespace {

const QString kHost = QStringLiteral("http://pool.test");
const QString kOther = QStringLiteral("http://other.test");
const QString kEmail = QStringLiteral("artwork-client@tripplanner.local");
const QString kPassword = QStringLiteral("secret");

} // namespace

class TstAssetLoginPool : public QObject
{
    Q_OBJECT

private slots:
    void oneIdentityIsOneEntry();
    void eachPartOfTheIdentityKeysItsOwnEntry();
    void anEntryStaysPutWhileOtherIdentitiesArrive();
    void everyChannelOfASessionSharesOnePool();
    void anUnwiredChannelKeepsItsOwnLogin();
    void aChannelIsReturnedToItsOwnLoginByANullPool();
};

void TstAssetLoginPool::oneIdentityIsOneEntry()
{
    AssetLoginPool pool;
    QCOMPARE(pool.identities(), 0);
    AssetLogin &first = pool.loginFor(kHost, kEmail, kPassword);
    AssetLogin &again = pool.loginFor(kHost, kEmail, kPassword);
    QCOMPARE(&first, &again);
    QCOMPARE(pool.identities(), 1);
}

void TstAssetLoginPool::eachPartOfTheIdentityKeysItsOwnEntry()
{
    // All three parts, because two are not enough: the same traveler against
    // two hosts is two sessions, and the same address with another password is
    // another account.
    AssetLoginPool pool;
    AssetLogin &base = pool.loginFor(kHost, kEmail, kPassword);
    QVERIFY(&base != &pool.loginFor(kOther, kEmail, kPassword));
    QVERIFY(&base != &pool.loginFor(kHost, QStringLiteral("packing@x"), kPassword));
    QVERIFY(&base != &pool.loginFor(kHost, kEmail, QStringLiteral("other")));
    QCOMPARE(pool.identities(), 4);

    // And the separator cannot be smuggled: an address carrying the character
    // the key is joined with must not read as another identity's entry.
    AssetLoginPool sneaky;
    AssetLogin &honest = sneaky.loginFor(kHost, kEmail, kPassword);
    AssetLogin &spliced =
        sneaky.loginFor(kHost + QLatin1Char('\n') + kEmail, kPassword, QString());
    QVERIFY(&honest != &spliced);
}

void TstAssetLoginPool::anEntryStaysPutWhileOtherIdentitiesArrive()
{
    // An in-flight login holds its entry by reference across the reply. A
    // container that relocated a value on insert would leave that reference
    // pointing at freed memory the moment a second identity signed in.
    AssetLoginPool pool;
    AssetLogin &held = pool.loginFor(kHost, kEmail, kPassword);
    held.error = QStringLiteral("held");
    for (int i = 0; i < 64; ++i)
        pool.loginFor(kHost, QStringLiteral("traveler%1@x").arg(i), kPassword);
    QCOMPARE(pool.identities(), 65);
    QCOMPARE(&held, &pool.loginFor(kHost, kEmail, kPassword));
    QCOMPARE(held.error, QStringLiteral("held"));
}

void TstAssetLoginPool::everyChannelOfASessionSharesOnePool()
{
    // The wiring the fix lives or dies by. Seven descriptors, one pool - which
    // is not the same as one login: the pool keeps packing and memories on
    // their own entries, and that is the previous test's job.
    ArtworkSession session;
    const AssetDescriptor *const wired[] = {
        &kArtworkDescriptor, &kCaptionDescriptor,  &kDayIdentityDescriptor,
        &kOccasionDescriptor, &kCheckinDescriptor, &kPackingDescriptor,
        &kMemoriesDescriptor};

    QSet<quintptr> pools;
    for (const AssetDescriptor *descriptor : wired) {
        AssetChannel *const channel = session.channel(*descriptor);
        QVERIFY2(channel, descriptor->name.data());
        QVERIFY2(channel->loginPool(), descriptor->name.data());
        pools.insert(quintptr(channel->loginPool()));
    }
    QCOMPARE(pools.size(), 1);
}

void TstAssetLoginPool::anUnwiredChannelKeepsItsOwnLogin()
{
    // Every test in this tree builds a channel this way, and so does any caller
    // holding one outside a session. Two of them share nothing.
    FakeArtworkTransport fake;
    AssetChannel first(fake, kDayIdentityDescriptor);
    AssetChannel second(fake, kOccasionDescriptor);
    QVERIFY(first.loginPool());
    QVERIFY(second.loginPool());
    QVERIFY(first.loginPool() != second.loginPool());
}

void TstAssetLoginPool::aChannelIsReturnedToItsOwnLoginByANullPool()
{
    FakeArtworkTransport fake;
    AssetLoginPool shared;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    AssetLoginPool *const own = channel.loginPool();
    channel.setLoginPool(&shared);
    QCOMPARE(channel.loginPool(), &shared);
    channel.setLoginPool(nullptr);
    QCOMPARE(channel.loginPool(), own);
}

QTEST_MAIN(TstAssetLoginPool)
#include "tst_asset_login_pool.moc"
