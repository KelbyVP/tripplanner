// Last-good occasion JSON. Raw PocketBase items. Temp directory, no AppData.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "OccasionCache.h"

class TstOccasionCache : public QObject
{
    Q_OBJECT

private slots:
    void writeThenReadRoundTripsItemsAndMapperVersion();
    void missingFileIsMissNoThrow();
    void corruptJsonIsMissNoThrow();
    void emptyItemsPersist();
    void upsertDayMergesWithoutDroppingOtherDates();
    void itemsForAndDayIdForMissAreEmpty();
    void writeFailsWhenLastGoodIsDirectory();
};

namespace {

QString lastGoodPath(const QString &dir)
{
    return QDir(dir).filePath(QStringLiteral("last-good.json"));
}

bool writeRaw(const QString &dir, const QByteArray &body)
{
    QFile f(lastGoodPath(dir));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(body);
    f.close();
    return true;
}

QJsonObject halifaxItem()
{
    QJsonObject item;
    item.insert(QStringLiteral("id"), QStringLiteral("o1"));
    item.insert(QStringLiteral("label"), QStringLiteral("Ashore / tender"));
    item.insert(QStringLiteral("kind"), QStringLiteral("transit"));
    item.insert(QStringLiteral("start"), QStringLiteral("08:00"));
    item.insert(QStringLiteral("end"), QStringLiteral("09:00"));
    item.insert(QStringLiteral("dress_code"), QStringLiteral("casual"));
    item.insert(QStringLiteral("day"), QStringLiteral("abc"));
    item.insert(QStringLiteral("eyebrow"), QString());
    item.insert(QStringLiteral("detail"), QString());
    return item;
}

} // namespace

void TstOccasionCache::writeThenReadRoundTripsItemsAndMapperVersion()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    OccasionCache cache(tmp.path());
    QJsonArray items;
    items.append(halifaxItem());
    cache.upsertDay(QStringLiteral("2026-09-28"), QStringLiteral("abc"), items);

    QJsonObject root;
    QVERIFY(cache.read(&root));
    QCOMPARE(root.value(QStringLiteral("mapper_version")).toInt(), 1);
    QCOMPARE(cache.dayIdFor(QStringLiteral("2026-09-28")), QStringLiteral("abc"));
    const QJsonArray got = cache.itemsFor(QStringLiteral("2026-09-28"));
    QCOMPARE(got.size(), 1);
    QCOMPARE(got.at(0).toObject().value(QStringLiteral("label")).toString(),
             QStringLiteral("Ashore / tender"));
}

void TstOccasionCache::missingFileIsMissNoThrow()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    OccasionCache cache(tmp.path());
    QJsonObject out;
    out.insert(QStringLiteral("keep"), QStringLiteral("me"));
    QVERIFY(!cache.read(&out));
    QCOMPARE(out.value(QStringLiteral("keep")).toString(), QStringLiteral("me"));
}

void TstOccasionCache::corruptJsonIsMissNoThrow()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(writeRaw(tmp.path(), QByteArrayLiteral("not-json{{{")));
    OccasionCache cache(tmp.path());
    QJsonObject out;
    out.insert(QStringLiteral("keep"), QStringLiteral("me"));
    QVERIFY(!cache.read(&out));
    QCOMPARE(out.value(QStringLiteral("keep")).toString(), QStringLiteral("me"));
}

void TstOccasionCache::emptyItemsPersist()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    OccasionCache cache(tmp.path());
    cache.upsertDay(QStringLiteral("2026-09-28"), QStringLiteral("abc"), QJsonArray());
    QJsonObject root;
    QVERIFY(cache.read(&root));
    const QJsonObject day =
        root.value(QStringLiteral("2026-09-28")).toObject();
    QVERIFY(day.contains(QStringLiteral("items")));
    QCOMPARE(day.value(QStringLiteral("items")).toArray().size(), 0);
    QCOMPARE(cache.itemsFor(QStringLiteral("2026-09-28")).size(), 0);
}

void TstOccasionCache::upsertDayMergesWithoutDroppingOtherDates()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    OccasionCache cache(tmp.path());
    QJsonArray first;
    first.append(halifaxItem());
    cache.upsertDay(QStringLiteral("2026-09-28"), QStringLiteral("abc"), first);
    QJsonArray sea;
    QJsonObject pool;
    pool.insert(QStringLiteral("id"), QStringLiteral("s1"));
    pool.insert(QStringLiteral("label"), QStringLiteral("Pool / open deck"));
    sea.append(pool);
    cache.upsertDay(QStringLiteral("2026-09-27"), QStringLiteral("sea"), sea);

    QCOMPARE(cache.dayIdFor(QStringLiteral("2026-09-28")), QStringLiteral("abc"));
    QCOMPARE(cache.itemsFor(QStringLiteral("2026-09-28")).size(), 1);
    QCOMPARE(cache.dayIdFor(QStringLiteral("2026-09-27")), QStringLiteral("sea"));
    QCOMPARE(cache.itemsFor(QStringLiteral("2026-09-27")).size(), 1);
}

void TstOccasionCache::itemsForAndDayIdForMissAreEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    OccasionCache cache(tmp.path());
    QVERIFY(cache.itemsFor(QStringLiteral("2026-09-28")).isEmpty());
    QVERIFY(cache.dayIdFor(QStringLiteral("2026-09-28")).isEmpty());
}

void TstOccasionCache::writeFailsWhenLastGoodIsDirectory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(QDir().mkpath(lastGoodPath(tmp.path())));
    OccasionCache cache(tmp.path());
    QJsonObject root;
    root.insert(QStringLiteral("mapper_version"), 1);
    QVERIFY(!cache.write(root));
}

QTEST_MAIN(TstOccasionCache)
#include "tst_occasion_cache.moc"
