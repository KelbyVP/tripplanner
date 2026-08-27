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

QTEST_MAIN(TstFonts)
#include "tst_fonts.moc"
