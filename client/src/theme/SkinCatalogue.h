#pragma once

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVector>

struct SkinTokens {
    QString id;
    QString name;
    QColor kraft;
    QColor card;
    QColor frame;
    QColor ink;
    QColor muted;
    QColor penRed;
    QColor stampFill;
    QColor navy;
    QColor rule;
    QColor tape;
    QColor grainLight;
    QColor grainDark;
    QColor ok;
    QColor warn;
    QColor alert;
};

// Normative skin table — Brief 06 / app-spec §2.7
class SkinCatalogue
{
public:
    /// The normative table, built once and shared by every caller.
    static const QVector<SkinTokens> &all();
    static SkinTokens byId(const QString &id);
    static QStringList ids();
};
