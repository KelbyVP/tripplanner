#include "TpNoModalDialogs.h"

#include <QtTest>

#include "Geo.h"
#include "RecordId.h"
#include "TravelerId.h"

#include <QJsonObject>
#include <QUuid>

#include <cmath>

class TstGeo : public QObject
{
    Q_OBJECT

private slots:
    void haversineMatchesTheWalkLibrary();
    void aZeroSeparationIsZero();
    void newRecordIdHasNoBraces();
    void travelerIdReadsAStringOrAnObject();
    void displayNamePrefersTheCheckinAuthor();
};

void expectKm(double got, double expect)
{
    QVERIFY(std::abs(got - expect) < 1e-6);
}

void TstGeo::haversineMatchesTheWalkLibrary()
{
    // host/tools/walk-geo-lib.mjs haversineKm, radius 6371 and 6371.0088.
    expectKm(haversineKm(40.7128, -74.0060, 51.5074, -0.1278, 6371.0),
             5570.222179737958);
    expectKm(haversineKm(44.6379, -63.5646, 40.7128, -74.0060, 6371.0088),
             957.6954724566722);
    expectKm(haversineKm(41.37, 2.18, 39.5546, 2.6288, 6371.0),
             205.40210549111288);
}

void TstGeo::aZeroSeparationIsZero()
{
    QCOMPARE(haversineKm(0, 0, 0, 0, 6371.0088), 0.0);
}

void TstGeo::newRecordIdHasNoBraces()
{
    const QString id = newRecordId();
    QCOMPARE(id.size(), 36);
    QVERIFY(!id.contains(QLatin1Char('{')));
    QVERIFY(!QUuid::fromString(id).isNull());
}

void TstGeo::travelerIdReadsAStringOrAnObject()
{
    QJsonObject asString;
    asString.insert(QStringLiteral("traveler"), QStringLiteral("t1"));
    QCOMPARE(travelerIdOf(asString), QStringLiteral("t1"));

    QJsonObject nested;
    nested.insert(QStringLiteral("id"), QStringLiteral("t2"));
    QJsonObject asObject;
    asObject.insert(QStringLiteral("traveler"), nested);
    QCOMPARE(travelerIdOf(asObject), QStringLiteral("t2"));
    QCOMPARE(travelerIdOf(QJsonObject()), QString());
}

void TstGeo::displayNamePrefersTheCheckinAuthor()
{
    QJsonObject createdBy;
    createdBy.insert(QStringLiteral("display_name"), QStringLiteral("Ada"));
    QJsonObject expand;
    expand.insert(QStringLiteral("created_by"), createdBy);
    QJsonObject row;
    row.insert(QStringLiteral("expand"), expand);
    QCOMPARE(displayNameOf(row), QStringLiteral("Ada"));

    QJsonObject user;
    user.insert(QStringLiteral("display_name"), QStringLiteral("Grace"));
    QJsonObject traveler;
    traveler.insert(QStringLiteral("user"), user);
    QJsonObject plan;
    plan.insert(QStringLiteral("traveler"), traveler);
    QCOMPARE(displayNameOf(plan), QStringLiteral("Grace"));
}

QTEST_MAIN(TstGeo)
#include "tst_geo.moc"
