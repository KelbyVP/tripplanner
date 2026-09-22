// Bundled font load. Catalogue tables live in kit; SkinController lives in client.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QFontDatabase>

#include "Fonts.h"

class TstFonts : public QObject
{
    Q_OBJECT

private slots:
    void bundledFontsLoad();
    void missingFontPathIsReported();
    void splashFontLoadsAlone();
    void remainingFontsLoadAsync();
};

void TstFonts::bundledFontsLoad()
{
    QVERIFY(loadBundledFonts());
    QVERIFY(journalFamiliesPresent());
    QVERIFY(QFontDatabase::families().contains(QLatin1String("Dancing Script")));
}

void TstFonts::missingFontPathIsReported()
{
    QStringList failed;
    QVERIFY(!loadFonts({QStringLiteral("sadf1sakj:/nope.ttf")}, &failed));
    QCOMPARE(failed.size(), 1);
}

void TstFonts::splashFontLoadsAlone()
{
    QStringList failed;
    QVERIFY(loadSplashFont(&failed));
    QCOMPARE(failed.size(), 0);
}

void TstFonts::remainingFontsLoadAsync()
{
    bool ok = false;
    bool called = false;
    loadRemainingFontsAsync([&](bool result) {
        ok = result;
        called = true;
    });
    // No QEventLoop (verify-ui forbids it). qWait pumps the GUI thread so the
    // queued font-registration lambda can run.
    for (int i = 0; i < 100 && !called; ++i)
        QTest::qWait(50);
    QVERIFY(called);
    QVERIFY(ok);
}

QTEST_MAIN(TstFonts)
#include "tst_fonts.moc"
