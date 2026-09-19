#include "TpNoModalDialogs.h"

#include <QtTest>
#include "../UpdateService.h"

class TstUpdateService : public QObject
{
    Q_OBJECT

private slots:
    void testVersionCompare();
    void testVersionCodeCompare();
};

void TstUpdateService::testVersionCompare()
{
    QVERIFY(UpdateService::isNewerVersion(QStringLiteral("0.6.1"), QStringLiteral("0.6.0")));
    QVERIFY(UpdateService::isNewerVersion(QStringLiteral("0.7.0"), QStringLiteral("0.6.0")));
    QVERIFY(UpdateService::isNewerVersion(QStringLiteral("1.0.0"), QStringLiteral("0.9.9")));

    QVERIFY(!UpdateService::isNewerVersion(QStringLiteral("0.6.0"), QStringLiteral("0.6.0")));
    QVERIFY(!UpdateService::isNewerVersion(QStringLiteral("0.5.9"), QStringLiteral("0.6.0")));
    QVERIFY(!UpdateService::isNewerVersion(QStringLiteral("0.6.0"), QStringLiteral("0.6.1")));
}

void TstUpdateService::testVersionCodeCompare()
{
    QVERIFY(UpdateService::isNewerVersionCode(601, 600));
    QVERIFY(UpdateService::isNewerVersionCode(1000, 600));
    QVERIFY(!UpdateService::isNewerVersionCode(600, 600));
    QVERIFY(!UpdateService::isNewerVersionCode(599, 600));
}

QTEST_MAIN(TstUpdateService)
#include "tst_update_service.moc"
