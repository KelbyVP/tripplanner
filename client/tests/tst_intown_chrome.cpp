#include "TpNoModalDialogs.h"

#include <QtTest>

#include "DestinationCatalogue.h"
#include "intown/InTownViewModel.h"

class TstInTownChrome : public QObject
{
    Q_OBJECT

private slots:
    void emptyPlateShowsStandardHonestCopy();
    void overlayRegisteredUnderPorts();
    void titleIsNormativeInTown();
    void initialAshoreStateIsEmpty();
};

void TstInTownChrome::emptyPlateShowsStandardHonestCopy()
{
    InTownViewModel vm;
    // Brief 20 K15, K25. Empty / offline / unready copy is locked: "No plan for this place yet."
    QCOMPARE(vm.emptyLine(), QStringLiteral("No plan for this place yet."));
    QVERIFY(vm.isEmpty());
}

void TstInTownChrome::overlayRegisteredUnderPorts()
{
    // Brief 20 K2: In Town is an overlay over the Ports tab
    QVERIFY(DestinationCatalogue::hasOverlay(QStringLiteral("intown")));
    QVERIFY(DestinationCatalogue::hasPage(QStringLiteral("intown")));
    QCOMPARE(DestinationCatalogue::tabUnder(QStringLiteral("intown")), QStringLiteral("ports"));
}

void TstInTownChrome::titleIsNormativeInTown()
{
    InTownViewModel vm;
    // Brief 20 K1: Working name is In Town
    QCOMPARE(vm.title(), QStringLiteral("In Town"));
}

void TstInTownChrome::initialAshoreStateIsEmpty()
{
    InTownViewModel vm;
    QVERIFY(vm.placeName().isEmpty());
    QVERIFY(vm.ashoreNumeral().isEmpty());
    QVERIFY(vm.ashoreUnit().isEmpty());
}

QTEST_MAIN(TstInTownChrome)
#include "tst_intown_chrome.moc"
