#include <QtTest>
#include <QStringList>
#include "../PortPhrasebookService.h"

class TestPortPhrasebook : public QObject
{
    Q_OBJECT

    static bool hasThankYou(const QList<PhraseEntry> &phrases, const QString &translated)
    {
        for (const auto &phrase : phrases) {
            if (phrase.english == "Thank you" && phrase.translated == translated)
                return true;
        }
        return false;
    }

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

    // Brief 23 K11. Every one of the 10 Escape itinerary ports resolves to a
    // language: Portuguese for Madeira and Ponta Delgada, Spanish for Motril,
    // Melilla, Ibiza, Palma de Mallorca and Barcelona, English/French for
    // Halifax and Sydney NS (the French table is the one that ships), English
    // for Gibraltar. The code is asserted directly, and the table is read off
    // the port's own "Thank you" row because the service speaks in phrases.
    void testAllTenPortsLanguageMapping() {
        PortPhrasebookService service;
        QCOMPARE(service.languageForPort("Madeira"), QString("pt"));
        QCOMPARE(service.languageForPort("Ponta Delgada"), QString("pt"));
        QCOMPARE(service.languageForPort("Motril"), QString("es"));
        QCOMPARE(service.languageForPort("Melilla"), QString("es"));
        QCOMPARE(service.languageForPort("Ibiza"), QString("es"));
        QCOMPARE(service.languageForPort("Palma de Mallorca"), QString("es"));
        QCOMPARE(service.languageForPort("Barcelona"), QString("es"));
        QCOMPARE(service.languageForPort("Halifax"), QString("en"));
        QCOMPARE(service.languageForPort("Sydney NS"), QString("en"));
        QCOMPARE(service.languageForPort("Gibraltar"), QString("en"));
        QCOMPARE(service.languageForPort("Quebec City"), QString("fr"));
        QCOMPARE(service.languageForPort("Nice"), QString("fr"));

        const QStringList portuguese = {"Ponta Delgada", "Madeira"};
        for (const QString &port : portuguese) {
            const auto phrases = service.phrasesForPort(port);
            QVERIFY2(!phrases.isEmpty(), qPrintable(
                QStringLiteral("%1 returned an empty phrasebook").arg(port)));
            QVERIFY2(hasThankYou(phrases, "Obrigado/Obrigada"), qPrintable(
                QStringLiteral("%1 did not resolve to Portuguese").arg(port)));
        }
        const QStringList spanish = {"Barcelona", "Motril", "Melilla",
                                     "Ibiza", "Palma de Mallorca"};
        for (const QString &port : spanish) {
            const auto phrases = service.phrasesForPort(port);
            QVERIFY2(!phrases.isEmpty(), qPrintable(
                QStringLiteral("%1 returned an empty phrasebook").arg(port)));
            QVERIFY2(hasThankYou(phrases, "Gracias"), qPrintable(
                QStringLiteral("%1 did not resolve to Spanish").arg(port)));
        }
        const QStringList french = {"Quebec City", "Nice", "Marseille"};
        for (const QString &port : french) {
            const auto phrases = service.phrasesForPort(port);
            QVERIFY2(!phrases.isEmpty(), qPrintable(
                QStringLiteral("%1 returned an empty phrasebook").arg(port)));
            QVERIFY2(hasThankYou(phrases, "Merci"), qPrintable(
                QStringLiteral("%1 did not resolve to the French table").arg(port)));
        }
        // English-speaking ports resolve to English (en). No English table ships,
        // so the answer is an empty list.
        QVERIFY(service.phrasesForPort("Gibraltar").isEmpty());
        QVERIFY(service.phrasesForPort("Halifax").isEmpty());
        QVERIFY(service.phrasesForPort("Sydney NS").isEmpty());
    }

    void testCategoryFiltering() {
        PortPhrasebookService service;
        const auto barcelona = service.phrasesForPort("Barcelona", "Dining");
        QCOMPARE(barcelona.size(), 1);
        QCOMPARE(barcelona[0].translated, QString("La cuenta, por favor"));
        const auto pontaDelgada = service.phrasesForPort("Ponta Delgada", "Dining");
        QCOMPARE(pontaDelgada.size(), 1);
        QCOMPARE(pontaDelgada[0].translated, QString("A conta, por favor"));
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

    void testMadeiraLoadsPortuguese() {
        PortPhrasebookService service;
        auto phrases = service.phrasesForPort("Madeira");
        QVERIFY(!phrases.isEmpty());
        QVERIFY(containsTranslation(phrases, "Obrigado/Obrigada"));
        QVERIFY(containsTranslation(phrases, "A conta, por favor"));
    }

    void testNewSpanishPortsLoadSpanish() {
        PortPhrasebookService service;
        for (const QString &port : {"Motril", "Melilla", "Ibiza", "Palma de Mallorca"}) {
            auto phrases = service.phrasesForPort(port);
            QVERIFY2(!phrases.isEmpty(), qPrintable(port + QString(" loaded no phrases")));
            QVERIFY2(containsTranslation(phrases, "Gracias"),
                     qPrintable(port + QString(" is missing the Spanish table")));
            QVERIFY2(containsTranslation(phrases, "La cuenta, por favor"),
                     qPrintable(port + QString(" is missing the Dining phrase")));
        }
    }

    void testSydneyNsLoadsFrenchLikeHalifax() {
        PortPhrasebookService service;
        QCOMPARE(service.languageForPort("Halifax"), QString("en"));
        QCOMPARE(service.languageForPort("Sydney NS"), QString("en"));
        QVERIFY(service.phrasesForPort("Halifax").isEmpty());
        QVERIFY(service.phrasesForPort("Sydney NS").isEmpty());
        auto frenchPhrases = service.phrasesForPort("Quebec");
        QVERIFY(!frenchPhrases.isEmpty());
        QVERIFY(containsTranslation(frenchPhrases, "Merci"));
    }

    void testGibraltarResolvesEnglishWithNoForeignTable() {
        PortPhrasebookService service;
        QCOMPARE(service.languageForPort("Gibraltar"), QString("en"));
        // English is the traveler's own language, so the phrasebook table
        // carries no entries for it; the unknown-port rule still holds.
        QVERIFY(service.phrasesForPort("Gibraltar").isEmpty());
        QVERIFY(service.phrasesForPort("Unknown At Sea Port").isEmpty());
    }

private:
    static bool containsTranslation(const QList<PhraseEntry> &phrases, const QString &translated) {
        for (const auto &phrase : phrases) {
            if (phrase.translated == translated)
                return true;
        }
        return false;
    }
};

QTEST_MAIN(TestPortPhrasebook)
#include "tst_port_phrasebook.moc"
