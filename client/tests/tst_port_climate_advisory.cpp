#include <QtTest>
#include "prepare/PortClimateAdvisoryService.h"

class tst_port_climate_advisory : public QObject {
    Q_OBJECT
private slots:
    void testNorthAtlanticVsMediterranean();
    void testUnitConversions();
    void testFallbackUnknownPort();
    void testAllPorts();
    void testCreateSingleton();
};

void tst_port_climate_advisory::testNorthAtlanticVsMediterranean() {
    PortClimateAdvisoryService service(nullptr);
    
    PortClimate halifax = service.climateForPort("Halifax");
    PortClimate ibiza = service.climateForPort("Ibiza");
    
    QVERIFY(halifax.tempMaxC < ibiza.tempMaxC);
    
    QStringList halifaxLayers = service.recommendedLayers("Halifax");
    QStringList ibizaLayers = service.recommendedLayers("Ibiza");
    
    QVERIFY(halifaxLayers.contains("Warm Fleece"));
    QVERIFY(halifaxLayers.contains("Rain Shell"));
    
    QVERIFY(!ibizaLayers.contains("Warm Fleece"));
    QVERIFY(ibizaLayers.contains("T-Shirt"));
}

void tst_port_climate_advisory::testUnitConversions() {
    PortClimateAdvisoryService service(nullptr);
    PortClimate p = service.climateForPort("Halifax");
    
    // Packing climate for the Halifax call, 2026-09-28, is 8 to 15 C.
    QCOMPARE(p.tempMinC, 8);
    QCOMPARE(p.tempMinF, 46);
    QCOMPARE(p.tempMaxC, 15);
    QCOMPARE(p.tempMaxF, 59);
}

void tst_port_climate_advisory::testFallbackUnknownPort() {
    PortClimateAdvisoryService service(nullptr);
    PortClimate p = service.climateForPort("UnknownCity");
    
    QCOMPARE(p.tempMinC, 15);
    QCOMPARE(p.tempMaxC, 20);
    QVERIFY(!p.advisoryText.isEmpty());
}

void tst_port_climate_advisory::testAllPorts() {
    PortClimateAdvisoryService service(nullptr);
    const QStringList ports = {
        "Halifax", "Sydney NS", "Ponta Delgada", "Madeira", "Gibraltar",
        "Motril", "Melilla", "Ibiza", "Palma", "Barcelona", "UnknownPort"
    };
    for (const auto &p : ports) {
        PortClimate c = service.climateForPort(p);
        QVERIFY(!c.advisoryText.isEmpty());
        QStringList layers = service.recommendedLayers(p);
        QVERIFY(!layers.isEmpty());
    }
}

void tst_port_climate_advisory::testCreateSingleton()
{
    PortClimateAdvisoryService *a = PortClimateAdvisoryService::create(nullptr, nullptr);
    PortClimateAdvisoryService *b = PortClimateAdvisoryService::create(nullptr, nullptr);
    QCOMPARE(a, b);
    QVERIFY(!a->climateForPort(QStringLiteral("Halifax")).advisoryText.isEmpty());
}

QTEST_APPLESS_MAIN(tst_port_climate_advisory)
#include "tst_port_climate_advisory.moc"
