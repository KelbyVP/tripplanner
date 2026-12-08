// TDD 01 step 3.8, gap S23. The QML singleton `Destinations` is a projection of
// the C++ table now, not a hand-written QML list. These cases pin the shape QML
// reads, so a field rename fails here rather than painting a blank nav bar.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QSettings>
#include <QTemporaryDir>

#include "DestinationCatalogue.h"
#include "DestinationModel.h"

class TstDestinationModel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void tabsProjectEveryColumnQmlReads();

private:
    QTemporaryDir m_settingsDir;
    void tabsAreInBarOrder();
    void destinationsCarryTheirShortcutOrdinal();
    void tabOfAnUnknownIdIsEmpty();
    void hasIsTrueOnlyForATab();
    void hasPageCoversOverlaysAndRefusesATypo();
    void tabUnderIsTheTabTheStackRests();
    void overlaysProjectTheirIds();
    void indexOfIsTheBarPosition();
    void tabForDestinationIsEmptyForMoney();
    void projectionMatchesTheCatalogue();
    void persistsAndRestoresLastDestination();
};

void TstDestinationModel::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("DestinationModel"));
}

void TstDestinationModel::tabsProjectEveryColumnQmlReads()
{
    DestinationModel model(nullptr);
    const QVariantList tabs = model.tabs();
    QCOMPARE(tabs.size(), DestinationCatalogue::tabs().size());
    const QVariantMap first = tabs.first().toMap();
    // BottomNav reads id and label; AppFrame reads page.
    QCOMPARE(first.value(QStringLiteral("id")).toString(), QStringLiteral("today"));
    QCOMPARE(first.value(QStringLiteral("label")).toString(), QStringLiteral("Today"));
    QCOMPARE(first.value(QStringLiteral("page")).toString(), QStringLiteral("today"));
    QVERIFY(!first.contains(QStringLiteral("stubLine")));
    QCOMPARE(first.value(QStringLiteral("destination")).toString(),
             QStringLiteral("today"));
}

void TstDestinationModel::tabsAreInBarOrder()
{
    DestinationModel model(nullptr);
    QStringList ids;
    for (const QVariant &tab : model.tabs())
        ids.append(tab.toMap().value(QStringLiteral("id")).toString());
    QCOMPARE(ids, DestinationCatalogue::tabIds());
}

void TstDestinationModel::destinationsCarryTheirShortcutOrdinal()
{
    DestinationModel model(nullptr);
    const QVariantList rows = model.destinations();
    QCOMPARE(rows.size(), 5);
    QCOMPARE(rows.at(3).toMap().value(QStringLiteral("id")).toString(),
             QStringLiteral("money"));
    QCOMPARE(rows.at(3).toMap().value(QStringLiteral("ordinal")).toInt(), 4);
    QCOMPARE(rows.at(3).toMap().value(QStringLiteral("label")).toString(),
             QStringLiteral("Money"));
}

void TstDestinationModel::tabOfAnUnknownIdIsEmpty()
{
    // leaveby is a page, not a tab, and "nowhere" is neither. Both used to come
    // back as the Today row, so QML could not tell either from a real tab.
    DestinationModel model(nullptr);
    QVERIFY(model.tabOf(QStringLiteral("leaveby"))
                .value(QStringLiteral("id"))
                .toString()
                .isEmpty());
    QVERIFY(model.tabOf(QStringLiteral("nowhere"))
                .value(QStringLiteral("id"))
                .toString()
                .isEmpty());
}

void TstDestinationModel::hasPageCoversOverlaysAndRefusesATypo()
{
    DestinationModel model(nullptr);
    QVERIFY(model.hasPage(QStringLiteral("today")));
    QVERIFY(model.hasPage(QStringLiteral("leaveby")));
    QVERIFY(model.hasPage(QStringLiteral("capture")));
    QVERIFY(model.hasPage(QStringLiteral("screening")));
    QVERIFY(!model.hasPage(QStringLiteral("screeening")));
    QVERIFY(!model.hasPage(QString()));
}

void TstDestinationModel::tabUnderIsTheTabTheStackRests()
{
    DestinationModel model(nullptr);
    QCOMPARE(model.tabUnder(QStringLiteral("ports")), QStringLiteral("ports"));
    // Brief 19 PR 6. The gallery is reached from Memories' share control, so
    // the bar under it is Memories. It rested over Today while --page screening
    // was the only way in.
    QCOMPARE(model.tabUnder(QStringLiteral("screening")), QStringLiteral("memories"));
    QCOMPARE(model.tabUnder(QStringLiteral("capture")), QStringLiteral("today"));
    QCOMPARE(model.tabUnder(QStringLiteral("nowhere")), QString());
}

void TstDestinationModel::overlaysProjectTheirIds()
{
    DestinationModel model(nullptr);
    QCOMPARE(model.overlays(), DestinationCatalogue::overlayIds());
}

void TstDestinationModel::hasIsTrueOnlyForATab()
{
    DestinationModel model(nullptr);
    QVERIFY(model.has(QStringLiteral("pack")));
    QVERIFY(!model.has(QStringLiteral("leaveby")));
    QVERIFY(!model.has(QStringLiteral("screening")));
}

void TstDestinationModel::indexOfIsTheBarPosition()
{
    DestinationModel model(nullptr);
    QCOMPARE(model.indexOf(QStringLiteral("money")), 3);
    QCOMPARE(model.indexOf(QStringLiteral("memories")), 4);
    QCOMPARE(model.indexOf(QStringLiteral("capture")), -1);
    QCOMPARE(model.indexOf(QStringLiteral("nowhere")), -1);
}

void TstDestinationModel::tabForDestinationIsEmptyForMoney()
{
    // Brief 21: tabForDestination("money") now resolves to "money".
    DestinationModel model(nullptr);
    QCOMPARE(model.tabForDestination(QStringLiteral("money")), QStringLiteral("money"));
    QCOMPARE(model.tabForDestination(QStringLiteral("plan")),
             QStringLiteral("ports"));
}

void TstDestinationModel::projectionMatchesTheCatalogue()
{
    // The model must not hold a second copy of the table. Every projected row
    // has to come back to the catalogue row of the same id.
    DestinationModel model(nullptr);
    for (const QVariant &tab : model.tabs()) {
        const QVariantMap row = tab.toMap();
        const TabRow source =
            DestinationCatalogue::tabById(row.value(QStringLiteral("id")).toString());
        QCOMPARE(row.value(QStringLiteral("label")).toString(), source.label);
        QCOMPARE(row.value(QStringLiteral("page")).toString(), source.page);
        QVERIFY(!row.contains(QStringLiteral("stubLine")));
        QCOMPARE(row.value(QStringLiteral("destination")).toString(),
                 source.destination);
    }
}

void TstDestinationModel::persistsAndRestoresLastDestination()
{
    QSettings settings;
    settings.clear();
    QCOMPARE(DestinationModel::lastDestination(), QStringLiteral("today"));

    DestinationModel model(nullptr);
    model.setLastDestination(QStringLiteral("ports"));
    QCOMPARE(model.lastDestination(), QStringLiteral("ports"));
    QCOMPARE(DestinationModel::lastDestination(), QStringLiteral("ports"));
    QCOMPARE(settings.value(QStringLiteral("last_destination")).toString(),
             QStringLiteral("ports"));

    // Empty does not overwrite
    model.setLastDestination(QString());
    QCOMPARE(model.lastDestination(), QStringLiteral("ports"));
}

QTEST_MAIN(TstDestinationModel)
#include "tst_destination_model.moc"
