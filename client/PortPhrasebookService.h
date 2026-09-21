#pragma once

#include <QObject>
#include <QString>
#include <QList>

struct PhraseEntry {
    QString category;
    QString english;
    QString translated;
    QString phonetic;

    bool operator==(const PhraseEntry& other) const {
        return category == other.category &&
               english == other.english &&
               translated == other.translated &&
               phonetic == other.phonetic;
    }
};

class PortPhrasebookService : public QObject
{
    Q_OBJECT
public:
    explicit PortPhrasebookService(QObject *parent = nullptr);

    /// The port's local language code (Brief 23 K11): es, pt, fr, or en.
    /// English ports carry no foreign phrase table.
    Q_INVOKABLE QString languageForPort(const QString &portName) const;

    Q_INVOKABLE QList<PhraseEntry> phrasesForPort(const QString &portName, const QString &category = QString()) const;
};
