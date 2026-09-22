// TDD 01 6.4.13, step 3.10, gap S22. app-spec 4.2 gives every screen the same
// three-part frame, and the client had none of it: no top bar, no scope chip,
// no bell, no status strip, and each screen drew its own head. The composition
// is pure and lives here; nothing about it is allowed to invent a value it was
// not given.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "FrameChrome.h"

class TstFrameChrome : public QObject
{
    Q_OBJECT

private slots:
    void tripLineNamesTheShipAndTheDay();
    void anUnknownShipOrDayPaintsNoTripLine();
    void oneTripIsPlainTextAndTwoIsAButton();
    void theScopeChipIsAbsentUntilAScopeExists();
    void aPrivateScopeCarriesTheLock();
    void theBellIsSilentAtZero();
    void aLargeUnreadCountIsTruncated();
    void theStatusStripAppearsOnlyWhenNotSynced();
    void whitespaceIsNotContent();
};

void TstFrameChrome::tripLineNamesTheShipAndTheDay()
{
    FrameChromeInput in;
    in.shipShortName = QStringLiteral("Escape");
    in.dayNumber = 6;
    const FrameChromeRow row = composeFrameChrome(in);
    QCOMPARE(row.tripLine, QString::fromUtf8("Escape \xC2\xB7 Day 6"));
}

void TstFrameChrome::anUnknownShipOrDayPaintsNoTripLine()
{
    // The frame never invents an identity. A day before the calendar answers
    // shows nothing, which is what the empty string means everywhere here.
    FrameChromeInput noShip;
    noShip.dayNumber = 6;
    QCOMPARE(composeFrameChrome(noShip).tripLine, QString());

    FrameChromeInput noDay;
    noDay.shipShortName = QStringLiteral("Escape");
    QCOMPARE(composeFrameChrome(noDay).tripLine, QString());

    FrameChromeInput negativeDay;
    negativeDay.shipShortName = QStringLiteral("Escape");
    negativeDay.dayNumber = -3;
    QCOMPARE(composeFrameChrome(negativeDay).tripLine, QString());
}

void TstFrameChrome::oneTripIsPlainTextAndTwoIsAButton()
{
    // Kelby 2026-09-22: create/select stay reachable with one trip. The select
    // sheet always offers New trip at the foot, so a control of one is useful.
    FrameChromeInput in;
    in.shipShortName = QStringLiteral("Escape");
    in.dayNumber = 6;
    in.tripCount = 1;
    QVERIFY(composeFrameChrome(in).tripIsButton);
    in.tripCount = 2;
    QVERIFY(composeFrameChrome(in).tripIsButton);
    in.tripCount = 0;
    QVERIFY(!composeFrameChrome(in).tripIsButton);
    // No trip line, no button, whatever the count says.
    in.shipShortName.clear();
    in.tripCount = 2;
    QVERIFY(!composeFrameChrome(in).tripIsButton);
}

void TstFrameChrome::theScopeChipIsAbsentUntilAScopeExists()
{
    // The client holds no scope rows yet - they arrive with the adopted store
    // (steps 3.5 / 5.1). An absent chip is the honest answer; a placeholder
    // would be a fabricated privacy boundary, which app-spec 4.3 forbids
    // outright by making scope never implicit.
    FrameChromeInput in;
    const FrameChromeRow row = composeFrameChrome(in);
    QCOMPARE(row.scopeLabel, QString());
    QVERIFY(!row.scopeLocked);
}

void TstFrameChrome::aPrivateScopeCarriesTheLock()
{
    FrameChromeInput in;
    in.scopeLabel = QStringLiteral("Kelby");
    in.scopePrivate = true;
    const FrameChromeRow row = composeFrameChrome(in);
    QCOMPARE(row.scopeLabel, QStringLiteral("Kelby"));
    QVERIFY(row.scopeLocked);

    // A lock with no label is not a chip. The glyph must never stand alone.
    FrameChromeInput lockOnly;
    lockOnly.scopePrivate = true;
    QVERIFY(!composeFrameChrome(lockOnly).scopeLocked);
}

void TstFrameChrome::theBellIsSilentAtZero()
{
    FrameChromeInput in;
    in.unreadCount = 0;
    QCOMPARE(composeFrameChrome(in).badgeText, QString());
    in.unreadCount = -1;
    QCOMPARE(composeFrameChrome(in).badgeText, QString());
    in.unreadCount = 3;
    QCOMPARE(composeFrameChrome(in).badgeText, QStringLiteral("3"));
}

void TstFrameChrome::aLargeUnreadCountIsTruncated()
{
    // A four-digit numeral in a 24 dp box is unreadable, and the exact count
    // past a hundred changes no decision.
    FrameChromeInput in;
    in.unreadCount = 99;
    QCOMPARE(composeFrameChrome(in).badgeText, QStringLiteral("99"));
    in.unreadCount = 100;
    QCOMPARE(composeFrameChrome(in).badgeText, QStringLiteral("99+"));
    in.unreadCount = 4210;
    QCOMPARE(composeFrameChrome(in).badgeText, QStringLiteral("99+"));
}

void TstFrameChrome::theStatusStripAppearsOnlyWhenNotSynced()
{
    // app-spec 5.2: present only when the state is not "synced". SyncChip
    // already composes the sentence; the frame decides whether it shows.
    FrameChromeInput synced;
    QVERIFY(!composeFrameChrome(synced).statusVisible);
    QCOMPARE(composeFrameChrome(synced).statusLine, QString());

    FrameChromeInput offline;
    offline.syncLine = QStringLiteral("Offline");
    const FrameChromeRow row = composeFrameChrome(offline);
    QVERIFY(row.statusVisible);
    QCOMPARE(row.statusLine, QStringLiteral("Offline"));
}

void TstFrameChrome::whitespaceIsNotContent()
{
    // A field of spaces from a curator paints an empty bar with a gap in it.
    FrameChromeInput in;
    in.shipShortName = QStringLiteral("   ");
    in.dayNumber = 6;
    in.scopeLabel = QStringLiteral("  ");
    in.scopePrivate = true;
    in.syncLine = QStringLiteral("   ");
    const FrameChromeRow row = composeFrameChrome(in);
    QCOMPARE(row.tripLine, QString());
    QCOMPARE(row.scopeLabel, QString());
    QVERIFY(!row.scopeLocked);
    QVERIFY(!row.statusVisible);
}

QTEST_MAIN(TstFrameChrome)
#include "tst_frame_chrome.moc"
