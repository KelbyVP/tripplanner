#include "PortPhrasebookService.h"

#include "PortPack.h"

PortPhrasebookService::PortPhrasebookService(QObject *parent)
    : QObject(parent)
{
}

QString PortPhrasebookService::languageForPort(const QString &portName) const
{
    return PortPack::languageFor(portName);
}

QList<PhraseEntry> PortPhrasebookService::phrasesForPort(const QString &portName, const QString &category) const
{
    return PortPack::phrasesFor(portName, category);
}
