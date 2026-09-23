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
    void lookLockInjectsHalifaxAndFiveSkins();
    void settersNoOpOnSameValue();
    void createBuildsTheSingleton();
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
    QVERIFY(!vm.isLookLocked());
}

void TstInTownChrome::lookLockInjectsHalifaxAndFiveSkins()
{
    InTownViewModel vm;
    QCOMPARE(vm.availableSkins().size(), 5);
    QVERIFY(vm.availableSkins().contains(QStringLiteral("ocean")));
    QVERIFY(vm.availableSkins().contains(QStringLiteral("sand")));
    QVERIFY(vm.availableSkins().contains(QStringLiteral("forest")));
    QVERIFY(vm.availableSkins().contains(QStringLiteral("glacier")));
    QVERIFY(vm.availableSkins().contains(QStringLiteral("slate")));

    vm.applyLookLock(QStringLiteral("glacier"));
    QVERIFY(vm.isLookLocked());
    QVERIFY(!vm.isEmpty());
    QCOMPARE(vm.placeName(), QStringLiteral("Halifax"));
    QCOMPARE(vm.ashoreNumeral(), QStringLiteral("7 h 41 m"));
    QCOMPARE(vm.ashoreUnit(), QStringLiteral("ashore"));
    QCOMPARE(vm.currentSkin(), QStringLiteral("glacier"));

    vm.clearLookLock();
    QVERIFY(!vm.isLookLocked());
    QVERIFY(vm.isEmpty());
}

void TstInTownChrome::settersNoOpOnSameValue()
{
    // Stack VMs must not call create()/instance(): the constructor plants
    // s_instance, and a destroyed stack object leaves a dangling singleton.
    InTownViewModel vm;
    vm.setPlaceName(QStringLiteral("Halifax"));
    vm.setPlaceName(QStringLiteral("Halifax"));
    vm.setAshore(QStringLiteral("1 h"), QStringLiteral("ashore"));
    vm.setAshore(QStringLiteral("1 h"), QStringLiteral("ashore"));
    vm.setIsEmpty(false);
    vm.setIsEmpty(false);
    QCOMPARE(vm.placeName(), QStringLiteral("Halifax"));
    QCOMPARE(vm.ashoreNumeral(), QStringLiteral("1 h"));
    QVERIFY(!vm.isEmpty());

    vm.applyLookLock(QString());
    QCOMPARE(vm.currentSkin(), QStringLiteral("ocean"));
    vm.clearLookLock();
}

void TstInTownChrome::createBuildsTheSingleton()
{
    InTownViewModel *made = InTownViewModel::create(nullptr, nullptr);
    QVERIFY(made);
    QCOMPARE(InTownViewModel::instance(), made);
    QCOMPARE(made->placeName(), QString());
}

QTEST_MAIN(TstInTownChrome)
#include "tst_intown_chrome.moc"

