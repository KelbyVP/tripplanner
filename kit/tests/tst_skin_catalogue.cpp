// SkinCatalogue token tables. SkinController persist/cycle lives in client;
// bundled font load lives in app.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "SkinCatalogue.h"

class TstSkinCatalogue : public QObject
{
    Q_OBJECT

private slots:
    void listsFiveSkins();
    void everyTokenIsSet();
    void stackedFillsAreDistinct();
    void tableIsBuiltOnce();
    void unknownIdFallsBackToFirst();
    void emptyIdFallsBackToFirst();
    void programmeUsesJournalHexes();
    void ladderFillsAreDistinct();
};

void TstSkinCatalogue::listsFiveSkins()
{
    const QStringList expected{
        QStringLiteral("programme"),
        QStringLiteral("port"),
        QStringLiteral("deck"),
        QStringLiteral("night"),
        QStringLiteral("chartroom"),
    };
    QCOMPARE(SkinCatalogue::ids(), expected);
    QCOMPARE(SkinCatalogue::all().size(), 5);
}

void TstSkinCatalogue::everyTokenIsSet()
{
    for (const auto &s : SkinCatalogue::all()) {
        QVERIFY2(!s.name.isEmpty(), qPrintable(s.id));
        QVERIFY2(!s.id.isEmpty(), qPrintable(s.id));
        QVERIFY2(s.kraft.isValid(), qPrintable(s.id));
        QVERIFY2(s.card.isValid(), qPrintable(s.id));
        QVERIFY2(s.frame.isValid(), qPrintable(s.id));
        QVERIFY2(s.ink.isValid(), qPrintable(s.id));
        QVERIFY2(s.muted.isValid(), qPrintable(s.id));
        QVERIFY2(s.penRed.isValid(), qPrintable(s.id));
        QVERIFY2(s.stampFill.isValid(), qPrintable(s.id));
        QVERIFY2(s.navy.isValid(), qPrintable(s.id));
        QVERIFY2(s.rule.isValid(), qPrintable(s.id));
        QVERIFY2(s.tape.isValid(), qPrintable(s.id));
        QVERIFY2(s.grainLight.isValid(), qPrintable(s.id));
        QVERIFY2(s.grainDark.isValid(), qPrintable(s.id));
        QVERIFY2(s.ok.isValid(), qPrintable(s.id));
        QVERIFY2(s.warn.isValid(), qPrintable(s.id));
        QVERIFY2(s.alert.isValid(), qPrintable(s.id));
    }
}

void TstSkinCatalogue::stackedFillsAreDistinct()
{
    for (const auto &s : SkinCatalogue::all()) {
        QVERIFY2(s.ink != s.navy, qPrintable(s.id + QStringLiteral(" ink==navy")));
        QVERIFY2(s.rule != s.ink, qPrintable(s.id + QStringLiteral(" rule==ink")));
    }
}

void TstSkinCatalogue::tableIsBuiltOnce()
{
    QCOMPARE(&SkinCatalogue::all(), &SkinCatalogue::all());
}

void TstSkinCatalogue::unknownIdFallsBackToFirst()
{
    QCOMPARE(SkinCatalogue::byId(QStringLiteral("no-such-skin")).id,
             SkinCatalogue::all().first().id);
}

void TstSkinCatalogue::emptyIdFallsBackToFirst()
{
    QCOMPARE(SkinCatalogue::byId(QString()).id, SkinCatalogue::all().first().id);
}

void TstSkinCatalogue::programmeUsesJournalHexes()
{
    const SkinTokens programme = SkinCatalogue::byId(QStringLiteral("programme"));
    QCOMPARE(programme.kraft, QColor::fromString("#e8dcc6"));
    QCOMPARE(programme.card, QColor::fromString("#f2e9d6"));
    QCOMPARE(programme.ink, QColor::fromString("#2b2a26"));
    QCOMPARE(programme.penRed, QColor::fromString("#a3301e"));
    QCOMPARE(programme.navy, QColor::fromString("#1f3a5f"));
    QCOMPARE(programme.ok, QColor::fromString("#2f6b4f"));
    QCOMPARE(programme.frame, QColor::fromString("#fbf7ec"));
    QCOMPARE(programme.warn, QColor::fromString("#8a4b00"));
    QCOMPARE(programme.alert, QColor::fromString("#b3402f"));
}

void TstSkinCatalogue::ladderFillsAreDistinct()
{
    for (const auto &s : SkinCatalogue::all()) {
        QVERIFY2(s.ok != s.warn, qPrintable(s.id));
        QVERIFY2(s.warn != s.alert, qPrintable(s.id));
        QVERIFY2(s.ok != s.alert, qPrintable(s.id));
    }
}

QTEST_MAIN(TstSkinCatalogue)
#include "tst_skin_catalogue.moc"
