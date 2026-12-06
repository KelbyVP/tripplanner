// The §2.7 skin-category map: eight categories, their table defaults, the
// leave-by row that applies at once, and the device-local override file
// written through JsonFileStore. The resolution table runs first, in table
// order, exactly as the wave spec pins it. Temp roots throughout. No sensor,
// no network: resolve() takes three signal values and one bool, and the
// signature pin at the foot of this file fails to compile if that grows.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QSignalSpy>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "JsonFileStore.h"
#include "SettingsModel.h"
#include "SkinCatalogue.h"
#include "SkinCategoryMap.h"

using Map = SkinCategoryMap;

namespace {

bool writeRaw(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool ok = file.write(bytes) == bytes.size();
    file.close();
    return ok;
}

} // namespace

class TstSkinCategoryMap : public QObject
{
    Q_OBJECT

private slots:
    void resolutionTableResolvesTheEightRows();
    void leaveByRowAppliesAtOnceWhateverTimeAndPlace();
    void storedOverrideRoundTrips();
    void unknownStoredSkinIdFallsBackToRowDefault();
    void unknownStoredCategoryIsDropped();
    void corruptFileIsAMissNeverACrash();
    void emptyRootDoesNoFileIo();
    void resetRestoresTheTableDefaults();
    void setCategorySkinRefusesAnUnknownCategoryOrSkin();
    void theSettingsModelPublishesTheMap();
    void theLeaveByPreviewReachesTheHookTheClientHolds();
    void resolveTakesNoSensorAndNoNetworkObject();
    void rowsProjectTheProposalTable();
};

void TstSkinCategoryMap::resolutionTableResolvesTheEightRows()
{
    // One assert per row of the app-spec §2.7 proposal table, in table order.
    // Rows 3 and 4 propose nothing today: their default is none.
    SkinCategoryMap map(QStringLiteral("/nonexistent-root-does-no-io"));
    QCOMPARE(map.resolve(Map::Light::Sun, Map::Time::Day, Map::Place::AtPlace, false),
             QStringLiteral("port"));
    QCOMPARE(map.resolve(Map::Light::Sun, Map::Time::Day, Map::Place::InTransit, false),
             QStringLiteral("port"));
    QCOMPARE(map.resolve(Map::Light::Bright, Map::Time::Day, Map::Place::InTransit, false),
             QString());
    QCOMPARE(map.resolve(Map::Light::Indoor, Map::Time::Day, Map::Place::InTransit, false),
             QString());
    QCOMPARE(map.resolve(Map::Light::Indoor, Map::Time::Dusk, Map::Place::Unknown, false),
             QString());
    QCOMPARE(map.resolve(Map::Light::Indoor, Map::Time::Night, Map::Place::InTransit, false),
             QStringLiteral("deck"));
    QCOMPARE(map.resolve(Map::Light::Dark, Map::Time::Night, Map::Place::AtPlace, false),
             QStringLiteral("night"));
    QCOMPARE(map.resolve(Map::Light::Dark, Map::Time::Night, Map::Place::InTransit, false),
             QStringLiteral("deck"));
}

void TstSkinCategoryMap::leaveByRowAppliesAtOnceWhateverTimeAndPlace()
{
    SkinCategoryMap map(QStringLiteral("/nonexistent-root-does-no-io"));
    // Row 8 matches on leaveByOpen && light == Sun, whatever Time and Place are.
    QCOMPARE(map.resolve(Map::Light::Sun, Map::Time::Night, Map::Place::AtPlace, true),
             QStringLiteral("port"));
    QCOMPARE(map.resolve(Map::Light::Sun, Map::Time::Day, Map::Place::InTransit, true),
             QStringLiteral("port"));
    QCOMPARE(map.resolve(Map::Light::Sun, Map::Time::Dusk, Map::Place::Unknown, true),
             QStringLiteral("port"));

    // The leave-by row applies at once: it wins over another row's override.
    SkinCategoryMap overridden{QString()};
    QVERIFY(overridden.setCategorySkin(QStringLiteral("sun_day_atplace"),
                                       QStringLiteral("chartroom")));
    QVERIFY(overridden.setCategorySkin(QStringLiteral("leaveby_sun"),
                                       QStringLiteral("deck")));
    QCOMPARE(overridden.resolve(Map::Light::Sun, Map::Time::Day, Map::Place::AtPlace, true),
             QStringLiteral("deck"));

    // Light is not Sun: the leave-by row does not match, the table answers.
    QCOMPARE(map.resolve(Map::Light::Dark, Map::Time::Night, Map::Place::InTransit, true),
             QStringLiteral("deck"));
    QCOMPARE(map.resolve(Map::Light::Bright, Map::Time::Day, Map::Place::InTransit, true),
             QString());
}

void TstSkinCategoryMap::storedOverrideRoundTrips()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());

    const QString path = root.path() + QStringLiteral("/skin/category-map.json");
    {
        SkinCategoryMap map(root.path());
        QVERIFY(map.setCategorySkin(QStringLiteral("dark_night_atplace"),
                                    QStringLiteral("chartroom")));
    }

    // One JSON object: version 1, and the categories that differ from the
    // table. The write went through JsonFileStore, so no scratch file is left.
    QJsonObject body;
    QVERIFY(JsonFileStore::read(path, &body));
    QCOMPARE(body.value(QStringLiteral("version")).toInt(), 1);
    const QJsonObject categories =
            body.value(QStringLiteral("categories")).toObject();
    QCOMPARE(categories.value(QStringLiteral("dark_night_atplace")).toString(),
             QStringLiteral("chartroom"));
    QVERIFY(!QFile::exists(JsonFileStore::tempPathFor(path)));

    SkinCategoryMap reader(root.path());
    QCOMPARE(reader.skinFor(QStringLiteral("dark_night_atplace")),
             QStringLiteral("chartroom"));
    QCOMPARE(reader.resolve(Map::Light::Dark, Map::Time::Night, Map::Place::AtPlace, false),
             QStringLiteral("chartroom"));
}

void TstSkinCategoryMap::unknownStoredSkinIdFallsBackToRowDefault()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = root.path() + QStringLiteral("/skin/category-map.json");
    QVERIFY(writeRaw(path,
                     QByteArrayLiteral("{\"version\":1,\"categories\":{"
                                       "\"dark_night_atplace\":\"mildew\","
                                       "\"sun_day_atplace\":\"plain\"}}")));

    // "mildew" is no catalogue id and Plain is not a catalogue id either
    // (the fifth skin is Chartroom): both rows fall back to their defaults.
    SkinCategoryMap map(root.path());
    QCOMPARE(map.skinFor(QStringLiteral("dark_night_atplace")),
             QStringLiteral("night"));
    QCOMPARE(map.skinFor(QStringLiteral("sun_day_atplace")), QStringLiteral("port"));
}

void TstSkinCategoryMap::unknownStoredCategoryIsDropped()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = root.path() + QStringLiteral("/skin/category-map.json");
    QVERIFY(writeRaw(path,
                     QByteArrayLiteral("{\"version\":1,\"categories\":{"
                                       "\"festival_deck\":\"chartroom\","
                                       "\"dark_night_intransit\":\"night\"}}")));

    SkinCategoryMap map(root.path());
    // The row the table has answers its override; the invented one is dropped.
    QCOMPARE(map.skinFor(QStringLiteral("dark_night_intransit")),
             QStringLiteral("night"));
    QCOMPARE(map.skinFor(QStringLiteral("festival_deck")), QString());
}

void TstSkinCategoryMap::corruptFileIsAMissNeverACrash()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = root.path() + QStringLiteral("/skin/category-map.json");
    QVERIFY(writeRaw(path, QByteArrayLiteral("not json at all")));

    SkinCategoryMap map(root.path());
    QCOMPARE(map.skinFor(QStringLiteral("dark_night_atplace")),
             QStringLiteral("night"));
    // The map still works after the miss, and the next write replaces it.
    QVERIFY(map.setCategorySkin(QStringLiteral("dark_night_atplace"),
                                QStringLiteral("deck")));
    SkinCategoryMap reader(root.path());
    QCOMPARE(reader.skinFor(QStringLiteral("dark_night_atplace")),
             QStringLiteral("deck"));
}

void TstSkinCategoryMap::emptyRootDoesNoFileIo()
{
    SkinCategoryMap map{QString()};
    // No path is derivable from an empty root, so no read and no write can
    // name a file at all.
    QVERIFY(map.filePath().isEmpty());
    QCOMPARE(map.resolve(Map::Light::Sun, Map::Time::Day, Map::Place::AtPlace, false),
             QStringLiteral("port"));
    QVERIFY(map.setCategorySkin(QStringLiteral("sun_day_atplace"),
                                QStringLiteral("chartroom")));
    QCOMPARE(map.resolve(Map::Light::Sun, Map::Time::Day, Map::Place::AtPlace, false),
             QStringLiteral("chartroom"));
    // In memory only: a fresh empty-root map starts from the table again.
    SkinCategoryMap fresh{QString()};
    QCOMPARE(fresh.skinFor(QStringLiteral("sun_day_atplace")), QStringLiteral("port"));
}

void TstSkinCategoryMap::resetRestoresTheTableDefaults()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    SkinCategoryMap map(root.path());
    QVERIFY(map.setCategorySkin(QStringLiteral("dark_night_intransit"),
                                QStringLiteral("night")));
    map.reset();
    QCOMPARE(map.skinFor(QStringLiteral("dark_night_intransit")),
             QStringLiteral("deck"));
    QCOMPARE(map.resolve(Map::Light::Dark, Map::Time::Night, Map::Place::InTransit, false),
             QStringLiteral("deck"));

    SkinCategoryMap reader(root.path());
    QCOMPARE(reader.skinFor(QStringLiteral("dark_night_intransit")),
             QStringLiteral("deck"));
}

void TstSkinCategoryMap::theSettingsModelPublishesTheMap()
{
    SettingsModel model(nullptr);
    QSignalSpy changed(&model, &SettingsModel::categoriesChanged);
    model.setCategorySkin(QStringLiteral("sun_day_atplace"), QStringLiteral("deck"));
    QCOMPARE(changed.count(), 1);
    bool saw = false;
    for (const QVariant &row : model.categories()) {
        const QVariantMap entry = row.toMap();
        if (entry.value(QStringLiteral("id")).toString() == QStringLiteral("sun_day_atplace")) {
            QCOMPARE(entry.value(QStringLiteral("skinId")).toString(), QStringLiteral("deck"));
            saw = true;
        }
    }
    QVERIFY(saw);
    model.setCategorySkin(QStringLiteral("festival_deck"), QStringLiteral("port"));
    QCOMPARE(changed.count(), 1);
    model.resetMap();
    QCOMPARE(changed.count(), 2);
    model.setCategorySkin(QStringLiteral("no-such-category"), QStringLiteral("deck"));
    QCOMPARE(changed.count(), 2);
    bool restored = false;
    for (const QVariant &row : model.categories()) {
        const QVariantMap entry = row.toMap();
        if (entry.value(QStringLiteral("id")).toString() == QStringLiteral("sun_day_atplace")) {
            QCOMPARE(entry.value(QStringLiteral("skinId")).toString(), QStringLiteral("port"));
            restored = true;
        }
    }
    QVERIFY(restored);
}

void TstSkinCategoryMap::setCategorySkinRefusesAnUnknownCategoryOrSkin()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    SkinCategoryMap map(root.path());
    QVERIFY(!map.setCategorySkin(QStringLiteral("festival_deck"),
                                 QStringLiteral("port")));
    QVERIFY(!map.setCategorySkin(QStringLiteral("dark_night_intransit"),
                                 QStringLiteral("mildew")));
    QCOMPARE(map.skinFor(QStringLiteral("dark_night_intransit")),
             QStringLiteral("deck"));
}

void TstSkinCategoryMap::resolveTakesNoSensorAndNoNetworkObject()
{
    // The signature is the pin: resolve reads three signal values and one
    // bool. There is no object to read a sensor or a network through, so it
    // cannot call either. A later parameter would fail this line to compile.
    using ResolveFn = QString (SkinCategoryMap::*)(
            SkinCategoryMap::Light, SkinCategoryMap::Time, SkinCategoryMap::Place,
            bool) const;
    const ResolveFn resolve = &SkinCategoryMap::resolve;
    QVERIFY(resolve != nullptr);
}

void TstSkinCategoryMap::rowsProjectTheProposalTable()
{
    // Eight rows, in table order, with the catalogue ids the spec names.
    const QVector<SkinCategoryMap::Row> &rows = SkinCategoryMap::rows();
    QCOMPARE(rows.size(), 8);
    QCOMPARE(rows.at(0).id, QStringLiteral("sun_day_atplace"));
    QCOMPARE(rows.at(0).defaultSkinId, QStringLiteral("port"));
    QCOMPARE(rows.at(1).id, QStringLiteral("sun_day_intransit"));
    QCOMPARE(rows.at(1).defaultSkinId, QStringLiteral("port"));
    QCOMPARE(rows.at(2).id, QStringLiteral("bright_day_intransit"));
    QVERIFY(rows.at(2).defaultSkinId.isEmpty());
    QCOMPARE(rows.at(3).id, QStringLiteral("indoor_day_dusk_any"));
    QVERIFY(rows.at(3).defaultSkinId.isEmpty());
    QCOMPARE(rows.at(4).id, QStringLiteral("indoor_night_intransit"));
    QCOMPARE(rows.at(4).defaultSkinId, QStringLiteral("deck"));
    QCOMPARE(rows.at(5).id, QStringLiteral("dark_night_atplace"));
    QCOMPARE(rows.at(5).defaultSkinId, QStringLiteral("night"));
    QCOMPARE(rows.at(6).id, QStringLiteral("dark_night_intransit"));
    QCOMPARE(rows.at(6).defaultSkinId, QStringLiteral("deck"));
    QCOMPARE(rows.at(7).id, QStringLiteral("leaveby_sun"));
    QCOMPARE(rows.at(7).defaultSkinId, QStringLiteral("port"));
    QVERIFY(rows.at(7).leaveByScreen);

    // Every label is a chip of at most two words.
    for (const SkinCategoryMap::Row &row : rows)
        QVERIFY2(row.label.split(QLatin1Char(' ')).size() <= 2,
                 qPrintable(row.label));
}

namespace {
QString g_previewed;
int g_previews = 0;
void recordPreview(const QString &state)
{
    g_previewed = state;
    ++g_previews;
}
} // namespace

void TstSkinCategoryMap::theLeaveByPreviewReachesTheHookTheClientHolds()
{
    SettingsModel model(nullptr);
    // No hook yet: the preview is a no-op, not a crash.
    SettingsModel::setLeaveByDemoHook(nullptr);
    model.previewLeaveByDemo(QStringLiteral("warn"));
    QCOMPARE(g_previews, 0);

    SettingsModel::setLeaveByDemoHook(&recordPreview);
    model.previewLeaveByDemo(QStringLiteral("alert"));
    QCOMPARE(g_previews, 1);
    QCOMPARE(g_previewed, QStringLiteral("alert"));
    SettingsModel::setLeaveByDemoHook(nullptr);
    model.previewLeaveByDemo(QStringLiteral("ok"));
    QCOMPARE(g_previews, 1);
}

QTEST_MAIN(TstSkinCategoryMap)
#include "tst_skin_category_map.moc"
