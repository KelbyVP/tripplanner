// TDD 01 Phase 5 step 5.0, Brief 15 K21. One device id, and it comes from
// core-kernel.
//
// Before this, `stubPlatformServices()` was the production path
// (CaptureController::wireProduction), and its deviceId() was a compile-time
// constant UUID - so every TripPlanner install on earth stamped the same
// device id on every capture row, every clock anchor and every check-in. K21
// says the sync conflict tie-break resolves on device id; a shared constant
// makes one device out of all of them, which is the same defect K21 forbids in
// the other direction.
//
// The stub stays, because tests want a fixed id. Production takes
// `platformServices()`, which persists a per-install id through
// `kvp::DeviceId`.

#include "platform/IPlatformServices.h"

#include <kvp/core/deviceid.h>

#include <QDir>
#include <QFile>
#include <QObject>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

class TstDeviceIdentity : public QObject
{
    Q_OBJECT

private slots:
    void cleanup();

    void productionServicesAreASingleton();
    void productionDeviceIdIsNotTheCompileTimeStub();
    void productionDeviceIdComesFromTheStoredFile();
    void productionDeviceIdIsStableAcrossCalls();
    void productionDeviceIdIsAUuid();
    void stubDeviceIdStaysConstantForTests();
    void bothServicesAnswerTheSameClockAndBootQuestions();
};

void TstDeviceIdentity::cleanup()
{
    kvp::SetDeviceIdPathForTest(QString());
    kvp::ClearDeviceIdCacheForTest();
}

void TstDeviceIdentity::productionServicesAreASingleton()
{
    QVERIFY(platformServices() != nullptr);
    QCOMPARE(platformServices(), platformServices());
    QVERIFY(platformServices() != stubPlatformServices());
}

void TstDeviceIdentity::productionDeviceIdIsNotTheCompileTimeStub()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    kvp::SetDeviceIdPathForTest(dir.filePath(QStringLiteral("device_id")));
    kvp::ClearDeviceIdCacheForTest();
    QVERIFY(platformServices()->deviceId() != stubPlatformServices()->deviceId());
}

void TstDeviceIdentity::productionDeviceIdComesFromTheStoredFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("device_id"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("11111111-2222-3333-4444-555555555555\n");
    f.close();
    kvp::SetDeviceIdPathForTest(path);
    kvp::ClearDeviceIdCacheForTest();
    QCOMPARE(platformServices()->deviceId(),
             QStringLiteral("11111111-2222-3333-4444-555555555555"));
}

void TstDeviceIdentity::productionDeviceIdIsStableAcrossCalls()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    kvp::SetDeviceIdPathForTest(dir.filePath(QStringLiteral("device_id")));
    kvp::ClearDeviceIdCacheForTest();
    const QString first = platformServices()->deviceId();
    QVERIFY(!first.isEmpty());
    QCOMPARE(platformServices()->deviceId(), first);
}

void TstDeviceIdentity::productionDeviceIdIsAUuid()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    kvp::SetDeviceIdPathForTest(dir.filePath(QStringLiteral("device_id")));
    kvp::ClearDeviceIdCacheForTest();
    QVERIFY(!QUuid::fromString(platformServices()->deviceId()).isNull());
}

void TstDeviceIdentity::stubDeviceIdStaysConstantForTests()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    kvp::SetDeviceIdPathForTest(dir.filePath(QStringLiteral("device_id")));
    kvp::ClearDeviceIdCacheForTest();
    const QString a = stubPlatformServices()->deviceId();
    kvp::ClearDeviceIdCacheForTest();
    QCOMPARE(stubPlatformServices()->deviceId(), a);
    QVERIFY(!a.isEmpty());
}

void TstDeviceIdentity::bothServicesAnswerTheSameClockAndBootQuestions()
{
    // The two differ in one answer only; the OS half is shared, not copied.
    QVERIFY(platformServices()->monotonicMs() >= 0);
    QCOMPARE(platformServices()->bootId(), stubPlatformServices()->bootId());
    QVERIFY(!platformServices()->bootId().isEmpty());
}

QTEST_APPLESS_MAIN(TstDeviceIdentity)
#include "tst_device_identity.moc"
