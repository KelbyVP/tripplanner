// SyncChip::compose, once. Both screens call this; neither holds a glyph table.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "SyncChip.h"

class TstSyncChip : public QObject
{
    Q_OBJECT

private slots:
    void syncChipComposesTheGlyphForEachState();
    void syncChipQueuedCountAndUnknownOccasionState();
};

namespace {

const QChar kOffline(0x26C5);
const QChar kFailed(0x26A0);
const QChar kDot(0x00B7);

QString offlineChip()
{
    return QString(kOffline) + QStringLiteral(" off");
}

} // namespace

void TstSyncChip::syncChipComposesTheGlyphForEachState()
{
    const QString idle = QStringLiteral("idle");
    QVERIFY(SyncChip::compose(SyncState::Ready, QStringLiteral("ready"), 0).isEmpty());
    QCOMPARE(SyncChip::compose(SyncState::Offline, idle, 0), offlineChip());
    QCOMPARE(SyncChip::compose(SyncState::Failed, idle, 0), QString(kFailed));

    QCOMPARE(SyncChip::compose(SyncState::Failed, QStringLiteral("offline"), 0),
             QString(kFailed));
    QCOMPARE(SyncChip::compose(SyncState::Ready, QStringLiteral("offline"), 0),
             offlineChip());
    QCOMPARE(SyncChip::compose(SyncState::Ready, QStringLiteral("failed"), 0),
             QString(kFailed));

    QVERIFY(SyncChip::compose(SyncState::Idle, QStringLiteral("checking"), 0).isEmpty());
    QVERIFY(SyncChip::compose(SyncState::Checking, QStringLiteral("checking"), 0).isEmpty());
}

void TstSyncChip::syncChipQueuedCountAndUnknownOccasionState()
{
    const QString idle = QStringLiteral("idle");
    QCOMPARE(SyncChip::compose(SyncState::Offline, idle, 0), offlineChip());
    QCOMPARE(SyncChip::compose(SyncState::Offline, idle, 3),
             offlineChip() + QLatin1Char(' ') + QString(kDot) + QStringLiteral(" 3"));
    QCOMPARE(SyncChip::compose(SyncState::Offline, idle, -1), offlineChip());
    QVERIFY(SyncChip::compose(SyncState::Ready, idle, 4).isEmpty());

    QVERIFY(SyncChip::compose(SyncState::Ready, QStringLiteral("bananas"), 0).isEmpty());
    QVERIFY(SyncChip::compose(SyncState::Ready, QString(), 0).isEmpty());
}

QTEST_MAIN(TstSyncChip)
#include "tst_sync_chip.moc"
