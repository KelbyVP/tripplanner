// TDD 01 6.4.4 / step 3.7. Width decides structure; a capability decides
// features. Theme.phoneChrome answered both questions with one operating-system
// read, so a camera control and a layout shared a predicate that is right for
// neither. The capability half lives here, named per capability, with the
// platform table pure so both answers are testable on one machine.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>

#include "fake/FakeCapabilities.h"
#include "platform/PlatformCapabilities.h"

class TstPlatformCapabilities : public QObject
{
    Q_OBJECT

private slots:
    void androidIsThePhoneShell();
    void windowsIsThePlanningMachine();
    void anUnknownPlatformTakesTheDesktopAnswer();
    void theCaseOfThePlatformNameDoesNotMatter();
    void theSingletonTakesItsDefaultsFromThisMachine();
    void anOverrideEmitsAndReverts();
    void resetRestoresEveryCapability();
    void productionExposesNoTestSetter();
};

void TstPlatformCapabilities::androidIsThePhoneShell()
{
    // app-spec 3.3: capture is primary input on the phone, and the phone shell
    // owns the whole screen. A keyboard is not assumed (app-spec 3.4).
    const PlatformDefaults phone =
        capabilityDefaultsFor(QStringLiteral("android"));
    QVERIFY(phone.hasCamera);
    QVERIFY(phone.ownsWholeScreen);
    QVERIFY(!phone.hasKeyboard);
}

void TstPlatformCapabilities::windowsIsThePlanningMachine()
{
    // app-spec 3.3: Windows is import only, no capture control, full shortcut
    // set. It runs in a window.
    const PlatformDefaults desktop =
        capabilityDefaultsFor(QStringLiteral("windows"));
    QVERIFY(!desktop.hasCamera);
    QVERIFY(!desktop.ownsWholeScreen);
    QVERIFY(desktop.hasKeyboard);
}

void TstPlatformCapabilities::anUnknownPlatformTakesTheDesktopAnswer()
{
    // Anything that is not the phone shell is a windowed machine with a
    // keyboard. Failing the other way would put a capture control on a device
    // this project has never built for.
    const PlatformDefaults other = capabilityDefaultsFor(QStringLiteral("linux"));
    QVERIFY(!other.hasCamera);
    QVERIFY(!other.ownsWholeScreen);
    QVERIFY(other.hasKeyboard);
    QCOMPARE(capabilityDefaultsFor(QString()).hasCamera, false);
}

void TstPlatformCapabilities::theCaseOfThePlatformNameDoesNotMatter()
{
    QVERIFY(capabilityDefaultsFor(QStringLiteral("Android")).hasCamera);
    QVERIFY(capabilityDefaultsFor(QStringLiteral("ANDROID")).hasCamera);
}

void TstPlatformCapabilities::theSingletonTakesItsDefaultsFromThisMachine()
{
    PlatformCapabilities caps(nullptr);
    const PlatformDefaults expected =
        capabilityDefaultsFor(PlatformCapabilities::platformName());
    QCOMPARE(caps.hasCamera(), expected.hasCamera);
    QCOMPARE(caps.hasKeyboard(), expected.hasKeyboard);
    QCOMPARE(caps.ownsWholeScreen(), expected.ownsWholeScreen);
}

void TstPlatformCapabilities::anOverrideEmitsAndReverts()
{
    // The stand-in is what a test flips. The production object has no setter,
    // so this machine's answer cannot be rewritten in place.
    FakeCapabilities caps;
    QSignalSpy spy(&caps, &ICapabilities::capabilitiesChanged);
    const bool before = caps.hasCamera();
    caps.setHasCamera(!before);
    QCOMPARE(caps.hasCamera(), !before);
    QCOMPARE(spy.count(), 1);
    // Setting the same value again is not a change and must not emit.
    caps.setHasCamera(!before);
    QCOMPARE(spy.count(), 1);
}

void TstPlatformCapabilities::resetRestoresEveryCapability()
{
    const PlatformDefaults expected =
        capabilityDefaultsFor(PlatformCapabilities::platformName());
    FakeCapabilities caps(expected);
    caps.setHasCamera(!expected.hasCamera);
    caps.setHasKeyboard(!expected.hasKeyboard);
    caps.setOwnsWholeScreen(!expected.ownsWholeScreen);
    QSignalSpy spy(&caps, &ICapabilities::capabilitiesChanged);
    caps.reset();
    QCOMPARE(caps.hasCamera(), expected.hasCamera);
    QCOMPARE(caps.hasKeyboard(), expected.hasKeyboard);
    QCOMPARE(caps.ownsWholeScreen(), expected.ownsWholeScreen);
    QCOMPARE(spy.count(), 1);
}

void TstPlatformCapabilities::productionExposesNoTestSetter()
{
    QFile header(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(
        QStringLiteral("client/platform/PlatformCapabilities.h")));
    QVERIFY(header.open(QIODevice::ReadOnly));
    const QByteArray text = header.readAll();
    QVERIFY2(!text.contains("ForTest"),
             "PlatformCapabilities grew a test setter again");
    QFile body(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(
        QStringLiteral("client/platform/PlatformCapabilities.cpp")));
    QVERIFY(body.open(QIODevice::ReadOnly));
    QVERIFY2(!body.readAll().contains("ForTest"),
             "PlatformCapabilities.cpp still carries a test setter");
}

QTEST_MAIN(TstPlatformCapabilities)
#include "tst_platform_capabilities.moc"
