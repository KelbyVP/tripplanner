#include "PortPhrasebookService.h"

PortPhrasebookService::PortPhrasebookService(QObject *parent)
    : QObject(parent)
{
}

QString PortPhrasebookService::languageForPort(const QString &portName) const
{
    // Brief 23 K11. All ten Escape ports resolve here; anything else is an
    // English-speaking or unknown port, which carries no foreign phrase table.
    if (portName.contains("Barcelona", Qt::CaseInsensitive) ||
        portName.contains("Spain", Qt::CaseInsensitive) ||
        portName.contains("Motril", Qt::CaseInsensitive) ||
        portName.contains("Melilla", Qt::CaseInsensitive) ||
        portName.contains("Ibiza", Qt::CaseInsensitive) ||
        portName.contains("Palma", Qt::CaseInsensitive)) {
        return "es";
    }
    if (portName.contains("Ponta Delgada", Qt::CaseInsensitive) ||
        portName.contains("Portugal", Qt::CaseInsensitive) ||
        portName.contains("Madeira", Qt::CaseInsensitive) ||
        portName.contains("Funchal", Qt::CaseInsensitive)) {
        return "pt";
    }
    if (portName.contains("Canada", Qt::CaseInsensitive) ||
        portName.contains("Quebec", Qt::CaseInsensitive) ||
        portName.contains("Halifax", Qt::CaseInsensitive) ||
        portName.contains("Sydney NS", Qt::CaseInsensitive) ||
        portName.contains("Nova Scotia", Qt::CaseInsensitive)) {
        return "fr";
    }
    return "en";
}

QList<PhraseEntry> PortPhrasebookService::phrasesForPort(const QString &portName, const QString &category) const
{
    const QString lang = languageForPort(portName);

    QList<PhraseEntry> allPhrases;

    if (lang == "es") {
        allPhrases = {
            {"Directions", "Where is the cruise port?", "¿Dónde está el puerto de cruceros?", "Dohn-deh es-tah el pwer-toh deh croo-seh-ros?"},
            {"Directions", "How much is a taxi to the ship?", "¿Cuánto cuesta un taxi al barco?", "Kwahn-toh kwes-tah oon tahx-ee ahl bahr-koh?"},
            {"Emergency", "Where is the hospital/pharmacy?", "¿Dónde está el hospital/la farmacia?", "Dohn-deh es-tah el os-pee-tahl/lah far-mah-see-ah?"},
            {"Dining", "Check, please", "La cuenta, por favor", "Lah kwen-tah, por fah-vor"},
            {"Numbers", "Thank you", "Gracias", "Grah-see-ahs"}
        };
    } else if (lang == "pt") {
        allPhrases = {
            {"Directions", "Where is the cruise port?", "Onde fica o porto de cruzeiros?", "Ohn-deh fee-kah oo por-too deh croo-zay-roos?"},
            {"Directions", "How much is a taxi to the ship?", "Quanto custa um táxi para o navio?", "Kwahn-too koos-tah oom tahx-ee pah-rah oo nah-vee-oo?"},
            {"Emergency", "Where is the hospital/pharmacy?", "Onde fica o hospital/farmácia?", "Ohn-deh fee-kah oo os-pee-tahl/far-mah-see-ah?"},
            {"Dining", "Check, please", "A conta, por favor", "Ah kohn-tah, por fah-vor"},
            {"Numbers", "Thank you", "Obrigado/Obrigada", "Oh-bree-gah-doo/Oh-bree-gah-dah"}
        };
    } else if (lang == "fr") {
        allPhrases = {
            {"Directions", "Where is the cruise port?", "Où est le port de croisière?", "Oo eh luh por duh krwah-zyehr?"},
            {"Directions", "How much is a taxi to the ship?", "Combien coûte un taxi pour le bateau?", "Kohm-byan koot uh tahx-ee poor luh bah-toh?"},
            {"Emergency", "Where is the hospital/pharmacy?", "Où est l'hôpital/la pharmacie?", "Oo eh loh-pee-tahl/lah far-mah-see?"},
            {"Dining", "Check, please", "L'addition, s'il vous plaît", "Lah-dee-syohn, seel voo pleh"},
            {"Numbers", "Thank you", "Merci", "Mehr-see"}
        };
    }

    if (category.isEmpty()) {
        return allPhrases;
    }

    QList<PhraseEntry> filtered;
    for (const auto &phrase : allPhrases) {
        if (phrase.category == category) {
            filtered.append(phrase);
        }
    }
    return filtered;
}
