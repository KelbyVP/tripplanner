#include "TpNoModalDialogs.h"

#include <QtTest>

#include "ChannelState.h"
#include "CheckinVerb.h"

class TstChannelState : public QObject
{
    Q_OBJECT

private slots:
    void channelWordsRoundTrip();
    void anUnknownWordIsIdle();
    void aFaultFollowsTheDayThenTheDiary();
    void checkinVerbsMatchThePackOrder();
};

void TstChannelState::channelWordsRoundTrip()
{
    const QStringList words = {QStringLiteral("idle"), QStringLiteral("checking"),
                               QStringLiteral("ready"), QStringLiteral("offline"),
                               QStringLiteral("failed")};
    for (const QString &word : words)
        QCOMPARE(ChannelState::toString(ChannelState::fromString(word)), word);
}

void TstChannelState::anUnknownWordIsIdle()
{
    QCOMPARE(ChannelState::fromString(QStringLiteral("empty")), SyncState::Idle);
    QCOMPARE(ChannelState::fromString(QString()), SyncState::Idle);
}

void TstChannelState::aFaultFollowsTheDayThenTheDiary()
{
    QCOMPARE(ChannelState::faultFor(SyncState::Failed, QStringLiteral("ready")),
             ChannelState::FailedSyncFault);
    QCOMPARE(ChannelState::faultFor(SyncState::Offline, QStringLiteral("failed")),
             ChannelState::OfflineSyncFault);
    QCOMPARE(ChannelState::faultFor(SyncState::Ready, QStringLiteral("offline")),
             ChannelState::OfflineSyncFault);
    QCOMPARE(ChannelState::faultFor(SyncState::Ready, QStringLiteral("failed")),
             ChannelState::FailedSyncFault);
    QCOMPARE(ChannelState::faultFor(SyncState::Ready, QStringLiteral("empty")),
             ChannelState::NoSyncFault);
}

void TstChannelState::checkinVerbsMatchThePackOrder()
{
    const QStringList names = checkinVerbNames();
    QCOMPARE(names, QStringList({QStringLiteral("still_out"), QStringLiteral("heading_back"),
                                 QStringLiteral("at_pier"), QStringLiteral("stopped")}));
    for (const QString &name : names)
        QCOMPARE(checkinVerbToString(checkinVerbFromString(name)), name);
    QCOMPARE(checkinVerbFromString(QStringLiteral("elsewhere")), CheckinVerb::Unknown);
    QCOMPARE(checkinVerbToString(CheckinVerb::Unknown), QString());
}

QTEST_MAIN(TstChannelState)
#include "tst_channel_state.moc"
