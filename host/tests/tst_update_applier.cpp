#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFileInfo>

#include "../UpdateApplier.h"

class TstUpdateApplier : public QObject
{
    Q_OBJECT

private slots:
    void targetDownloadPathUsesVersion();
    void desktopApplyPackageFailsClosed();
    void constructorIsReachable();
};

void TstUpdateApplier::targetDownloadPathUsesVersion()
{
    const QString path = UpdateApplier::targetDownloadPath(QStringLiteral("0.6.8"));
    QVERIFY(path.endsWith(QStringLiteral("TripPlanner-0.6.8.apk")));
    QVERIFY(path.contains(QStringLiteral("updates")));
    const QFileInfo info(path);
    QVERIFY(info.dir().exists());
}

void TstUpdateApplier::desktopApplyPackageFailsClosed()
{
#if defined(Q_OS_ANDROID)
    QSKIP("Desktop-only applyPackage guard");
#else
    QString err;
    QVERIFY(!UpdateApplier::applyPackage(QStringLiteral("/tmp/fake.apk"), &err));
    QVERIFY(err.contains(QStringLiteral("Android")));
    QVERIFY(!UpdateApplier::applyPackage(QStringLiteral("/tmp/fake.apk"), nullptr));
#endif
}

void TstUpdateApplier::constructorIsReachable()
{
    UpdateApplier applier;
    Q_UNUSED(applier);
}

QTEST_MAIN(TstUpdateApplier)
#include "tst_update_applier.moc"
