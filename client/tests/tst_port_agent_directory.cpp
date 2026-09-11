#include <QtTest>
#include "PortAgentDirectory.h"

class tst_PortAgentDirectory : public QObject {
    Q_OBJECT

private slots:
    void testGibraltar() {
        auto contact = PortAgentDirectory::contactForPort("Gibraltar");
        QCOMPARE(contact.localEmergencyNumber, QString("999"));
        QVERIFY(!contact.agencyName.isEmpty());
    }

    void testPontaDelgada() {
        auto contact = PortAgentDirectory::contactForPort("Ponta Delgada");
        QCOMPARE(contact.localEmergencyNumber, QString("112"));
    }
    
    void testHalifax() {
        auto contact = PortAgentDirectory::contactForPort("Halifax");
        QCOMPARE(contact.localEmergencyNumber, QString("911"));
    }

    void testFallback() {
        auto contact = PortAgentDirectory::contactForPort("Unknown Sea Day");
        QCOMPARE(contact.agencyName, QString("Ship Guest Services"));
        QCOMPARE(contact.localEmergencyNumber, QString(""));
    }

    void testAllPorts() {
        const QStringList ports = {
            "Halifax", "Sydney NS", "Ponta Delgada", "Madeira", "Gibraltar",
            "Motril", "Melilla", "Ibiza", "Palma de Mallorca", "Barcelona", "Unknown"
        };
        for (const auto &p : ports) {
            auto c = PortAgentDirectory::contactForPort(p);
            QVERIFY(!c.agencyName.isEmpty());
        }
    }
};

QTEST_APPLESS_MAIN(tst_PortAgentDirectory)
#include "tst_port_agent_directory.moc"
