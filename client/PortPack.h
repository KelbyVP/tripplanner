#pragma once

#include "PortAgentDirectory.h"
#include "PortPhrasebookService.h"

#include <QString>
#include <optional>

struct PortCoord {
    double lat = 0;
    double lon = 0;
};

class PortPack
{
public:
    static std::optional<PortCoord> coordFor(const QString &portName);
    static PortAgentContact contactFor(const QString &portName);
    static QString countryFor(const QString &portName);
    static QString languageFor(const QString &portName);
    static QList<PhraseEntry> phrasesFor(const QString &portName, const QString &category);
};
