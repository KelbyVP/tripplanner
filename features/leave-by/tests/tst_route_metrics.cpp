#include <QtTest>
#include "RouteMetricsService.h"
#include <QTemporaryFile>

class tst_route_metrics : public QObject {
    Q_OBJECT

private slots:
    void testHaversineDistance();
    void testWalkDuration();
    void testTaxiDuration();
    void testFormatComparison();
    void testLoadManifest();
};

void tst_route_metrics::testHaversineDistance() {
    // Halifax pier to centre: Pier 22 is ~ 44.636, -63.567. Centre is ~ 44.643, -63.573
    // NY to London: 40.7128, -74.0060 -> 51.5074, -0.1278 is about 5570 km
    double d = RouteMetricsService::haversineDistance(40.7128, -74.0060, 51.5074, -0.1278);
    QVERIFY(d > 5500 && d < 5600);
    
    // Test 0 distance
    double d0 = RouteMetricsService::haversineDistance(44.6, -63.5, 44.6, -63.5);
    QCOMPARE(d0, 0.0);
}

void tst_route_metrics::testWalkDuration() {
    // 1.27 km at 4.5 km/h = 17 min
    QCOMPARE(RouteMetricsService::estimateWalkDuration(1.27, 4.5), 17);
    // 0 km
    QCOMPARE(RouteMetricsService::estimateWalkDuration(0.0), 0);
    // speed <= 0
    QCOMPARE(RouteMetricsService::estimateWalkDuration(1.0, 0.0), 0);
}

void tst_route_metrics::testTaxiDuration() {
    QCOMPARE(RouteMetricsService::estimateTaxiDuration(1.27, 25.0, 4), 7);
    // speed <= 0 returns overhead
    QCOMPARE(RouteMetricsService::estimateTaxiDuration(1.27, 0.0, 5), 5);
}

void tst_route_metrics::testFormatComparison() {
    QString res = RouteMetricsService::formatTravelComparison(17, 1.27, 8);
    // "17 min walk (1.3 km) - 8 min taxi"
    QCOMPARE(res, QString("17 min walk (1.3 km) %1 8 min taxi").arg(QChar(0x00B7)));
}

void tst_route_metrics::testLoadManifest() {
    QTemporaryFile file;
    QVERIFY(file.open());
    file.write("{\n"
        "\"by_port\": {\n"
        "    \"Halifax\": {\n"
        "        \"walk_min\": 17,\n"
        "        \"taxi_min\": 8\n"
        "    }\n"
        "}\n"
        "}\n");
    file.close();

    RouteMetricsService service;
    service.loadManifest(file.fileName());
    
    QVariantMap halifax = service.getPortMetrics("Halifax");
    QCOMPARE(halifax.value("walk_min").toInt(), 17);
    QCOMPARE(halifax.value("taxi_min").toInt(), 8);
    
    QVariantMap missing = service.getPortMetrics("Missing");
    QVERIFY(missing.isEmpty());

    // Test non-existent file
    RouteMetricsService missingService;
    missingService.loadManifest("non_existent_file.json");

    // Test root object without by_port key
    QTemporaryFile fileDirect;
    QVERIFY(fileDirect.open());
    fileDirect.write("{\"Ibiza\": {\"walk_min\": 10}}");
    fileDirect.close();

    RouteMetricsService directService;
    directService.loadManifest(fileDirect.fileName());
    QCOMPARE(directService.getPortMetrics("Ibiza").value("walk_min").toInt(), 10);
}

QTEST_APPLESS_MAIN(tst_route_metrics)
#include "tst_route_metrics.moc"
