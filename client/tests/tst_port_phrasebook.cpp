#include <QtTest>
#include "../PortPhrasebookService.h"

class TestPortPhrasebook : public QObject
{
    Q_OBJECT

private slots:
    void testLanguageSelectionPontaDelgada() {
        PortPhrasebookService service;
        auto phrases = service.phrasesForPort("Ponta Delgada");
        QVERIFY(!phrases.isEmpty());
        bool found = false;
        for (const auto& phrase : phrases) {
            if (phrase.english == "Thank you" && phrase.translated == "Obrigado/Obrigada") {
                found = true;
                break;
            }
        }
        QVERIFY2(found, "Portuguese phrases not loaded for Ponta Delgada");
    }

    void testLanguageSelectionBarcelona() {
        PortPhrasebookService service;
        auto phrases = service.phrasesForPort("Barcelona");
        QVERIFY(!phrases.isEmpty());
        bool found = false;
        for (const auto& phrase : phrases) {
            if (phrase.english == "Thank you" && phrase.translated == "Gracias") {
                found = true;
                break;
            }
        }
        QVERIFY2(found, "Spanish phrases not loaded for Barcelona");
    }

    void testCategoryFilteringAndEmergency() {
        PortPhrasebookService service;
        auto emergencyPhrases = service.phrasesForPort("Quebec", "Emergency");
        QCOMPARE(emergencyPhrases.size(), 1);
        QCOMPARE(emergencyPhrases[0].category, QString("Emergency"));
        QCOMPARE(emergencyPhrases[0].english, QString("Where is the hospital/pharmacy?"));
        QCOMPARE(emergencyPhrases[0].translated, QString("Où est l'hôpital/la pharmacie?"));
    }

    void testOperatorEqualsAndUnknownPort() {
        PhraseEntry e1{"Dining", "Water", "Agua", "Ah-gwah"};
        PhraseEntry e2{"Dining", "Water", "Agua", "Ah-gwah"};
        PhraseEntry e3{"Dining", "Bread", "Pan", "Pahn"};
        QVERIFY(e1 == e2);
        QVERIFY(!(e1 == e3));

        PortPhrasebookService service;
        auto unknown = service.phrasesForPort("Unknown At Sea Port");
        QVERIFY(unknown.isEmpty());
    }
};

QTEST_MAIN(TestPortPhrasebook)
#include "tst_port_phrasebook.moc"
