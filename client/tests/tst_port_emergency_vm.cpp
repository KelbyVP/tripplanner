// Brief 23 PR 1. PortEmergencyViewModel: port selection, category filtering,
// RFC 3966 dialing with the desktop clipboard fallback, and the unknown-port
// fallback. QSignalSpy only - no QML engine.
#include <QtTest>
#include <QClipboard>
#include <QGuiApplication>
#include <QSignalSpy>
#include <QVariantMap>

#include "PortEmergencyViewModel.h"

class tst_PortEmergencyViewModel : public QObject
{
    Q_OBJECT

private slots:
    // Brief 23 PR 1: Barcelona, Ponta Delgada and Halifax load the correct
    // agency and the 112 / 112 / 911 national numbers.
    void testPortSelection()
    {
        PortEmergencyViewModel vm(nullptr);
        QSignalSpy portSpy(&vm, &PortEmergencyViewModel::portChanged);

        vm.selectPort(QStringLiteral("Barcelona"));
        QCOMPARE(vm.portName(), QStringLiteral("Barcelona"));
        QCOMPARE(vm.countryName(), QStringLiteral("Spain"));
        QCOMPARE(vm.agencyName(), QStringLiteral("BCN Port Agency"));
        QCOMPARE(vm.localEmergencyNumber(), QStringLiteral("112"));
        QCOMPARE(vm.phone(), QStringLiteral("+34 93 442 33 44"));
        QCOMPARE(vm.emergencyPhone(), QStringLiteral("+34 93 442 33 44"));
        QCOMPARE(vm.address(), QStringLiteral("Moll Adossat, Barcelona"));
        QCOMPARE(portSpy.count(), 1);

        vm.selectPort(QStringLiteral("Ponta Delgada"));
        QCOMPARE(vm.agencyName(), QStringLiteral("Bensaude Shipping"));
        QCOMPARE(vm.localEmergencyNumber(), QStringLiteral("112"));
        QCOMPARE(vm.countryName(), QStringLiteral("Portugal"));

        vm.selectPort(QStringLiteral("Halifax"));
        QCOMPARE(vm.agencyName(), QStringLiteral("F.K. Warren Ltd."));
        QCOMPARE(vm.localEmergencyNumber(), QStringLiteral("911"));
        QCOMPARE(vm.countryName(), QStringLiteral("Canada"));
        QCOMPARE(portSpy.count(), 3);

        // Re-selecting the same port re-emits nothing.
        vm.selectPort(QStringLiteral("Halifax"));
        QCOMPARE(portSpy.count(), 3);
    }

    // Dining filtering through the VM property, with the category resetting
    // when a different port is selected.
    void testCategoryFiltering()
    {
        PortEmergencyViewModel vm(nullptr);
        QSignalSpy categorySpy(&vm, &PortEmergencyViewModel::categoryChanged);
        QSignalSpy phrasesSpy(&vm, &PortEmergencyViewModel::phrasesChanged);

        vm.selectPort(QStringLiteral("Barcelona"));
        QCOMPARE(phrasesSpy.count(), 1);
        vm.setSelectedCategory(QStringLiteral("Dining"));
        QCOMPARE(categorySpy.count(), 1);
        QCOMPARE(phrasesSpy.count(), 2);
        QCOMPARE(vm.selectedCategory(), QStringLiteral("Dining"));

        const QVariantList dining = vm.phrases();
        QCOMPARE(dining.size(), 1);
        const QVariantMap card = dining.first().toMap();
        QCOMPARE(card.value(QStringLiteral("english")).toString(),
                 QStringLiteral("Check, please"));
        QCOMPARE(card.value(QStringLiteral("translated")).toString(),
                 QStringLiteral("La cuenta, por favor"));
        QCOMPARE(card.value(QStringLiteral("category")).toString(),
                 QStringLiteral("Dining"));
        QVERIFY(!card.value(QStringLiteral("phonetic")).toString().isEmpty());

        // A port change resets the filter back to All and re-answers phrases.
        vm.selectPort(QStringLiteral("Ponta Delgada"));
        QCOMPARE(vm.selectedCategory(), QString());
        QCOMPARE(categorySpy.count(), 2);
        QCOMPARE(phrasesSpy.count(), 4);
        const QVariantList all = vm.phrases();
        QCOMPARE(all.size(), 5);
        QCOMPARE(all.first().toMap().value(QStringLiteral("translated")).toString(),
                 QStringLiteral("Onde fica o porto de cruzeiros?"));
    }

    // K6. RFC 3966: whitespace, hyphens, dots and parentheses are stripped
    // before the tel: URL is formed. On a desktop (no telephony handler) the
    // dial lands on the clipboard and emits numberCopied().
    void testNumberSanitizationAndDesktopFallback()
    {
        PortEmergencyViewModel vm(nullptr);
        QGuiApplication::clipboard()->setText(QStringLiteral("sentinel"));
        QSignalSpy copiedSpy(&vm, &PortEmergencyViewModel::numberCopied);

        vm.dialNumber(QStringLiteral("+34 958 60 12 11"));
        QCOMPARE(copiedSpy.count(), 1);
        QCOMPARE(QGuiApplication::clipboard()->text(),
                 QStringLiteral("+34958601211"));

        vm.dialNumber(QStringLiteral("+1 (902) 423-8136"));
        QCOMPARE(copiedSpy.count(), 2);
        QCOMPARE(QGuiApplication::clipboard()->text(),
                 QStringLiteral("+19024238136"));

        // copyNumber shares the sanitize rule and the signal.
        vm.copyNumber(QStringLiteral("+350 200 75060"));
        QCOMPARE(copiedSpy.count(), 3);
        QCOMPARE(QGuiApplication::clipboard()->text(),
                 QStringLiteral("+35020075060"));

        // Nothing to dial, nothing copied, nothing emitted.
        QGuiApplication::clipboard()->setText(QStringLiteral("sentinel"));
        vm.dialNumber(QStringLiteral("   "));
        vm.copyNumber(QString());
        QCOMPARE(copiedSpy.count(), 3);
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("sentinel"));
    }

    void testCopyAddress()
    {
        PortEmergencyViewModel vm(nullptr);
        QSignalSpy addressSpy(&vm, &PortEmergencyViewModel::addressCopied);
        QGuiApplication::clipboard()->setText(QStringLiteral("sentinel"));

        vm.selectPort(QStringLiteral("Gibraltar"));
        vm.copyAddress();
        QCOMPARE(addressSpy.count(), 1);
        QCOMPARE(QGuiApplication::clipboard()->text(),
                 QStringLiteral("Cloister Building, Irish Town"));
    }

    void testRemainingPortCountriesAndCategoryNoop()
    {
        PortEmergencyViewModel vm(nullptr);
        vm.selectPort(QStringLiteral("Sydney NS"));
        QCOMPARE(vm.countryName(), QStringLiteral("Canada"));
        vm.selectPort(QStringLiteral("Madeira"));
        QCOMPARE(vm.countryName(), QStringLiteral("Portugal"));
        vm.selectPort(QStringLiteral("Motril"));
        QCOMPARE(vm.countryName(), QStringLiteral("Spain"));
        vm.selectPort(QStringLiteral("Melilla"));
        QCOMPARE(vm.countryName(), QStringLiteral("Spain"));
        vm.selectPort(QStringLiteral("Ibiza"));
        QCOMPARE(vm.countryName(), QStringLiteral("Spain"));
        vm.selectPort(QStringLiteral("Palma de Mallorca"));
        QCOMPARE(vm.countryName(), QStringLiteral("Spain"));

        QSignalSpy categorySpy(&vm, &PortEmergencyViewModel::categoryChanged);
        vm.setSelectedCategory(QStringLiteral("Dining"));
        QCOMPARE(categorySpy.count(), 1);
        vm.setSelectedCategory(QStringLiteral("Dining"));
        QCOMPARE(categorySpy.count(), 1);
    }

    // "Sea Day" is not an itinerary port: Ship Guest Services answers, the
    // phrasebook is empty, and nothing crashes.
    void testUnknownPortFallback()
    {
        PortEmergencyViewModel vm(nullptr);
        vm.selectPort(QStringLiteral("Sea Day"));
        QCOMPARE(vm.agencyName(), QStringLiteral("Ship Guest Services"));
        QCOMPARE(vm.localEmergencyNumber(), QString());
        QVERIFY(vm.phrases().isEmpty());
        QCOMPARE(vm.portName(), QStringLiteral("Sea Day"));

        vm.setSelectedCategory(QStringLiteral("Emergency"));
        QVERIFY(vm.phrases().isEmpty());

        vm.copyAddress();
        QGuiApplication::clipboard()->clear();
        vm.dialNumber(QStringLiteral("Dial 0"));
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("Dial0"));
    }
};

QTEST_MAIN(tst_PortEmergencyViewModel)
#include "tst_port_emergency_vm.moc"
