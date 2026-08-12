#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

struct SkinTokens {
    QString id;
    QString name;
    QString ground;
    QString groundCard;
    QString groundRule;
    QString textPrimary;
    QString textSecondary;
    QString accent;
    QString bridgeGround;
    QString bridgeText;
    QString bridgeAccent;
    QString warn;
    QString alert;
    QString ok;
    QString info;
    bool ornament{true};
    bool useSerif{true};
    int bodySize{16};
    int bodyWeight{400};
    int targetMin{48};
};

// Normative skin table — Brief 06 / app-spec §2.7
class SkinCatalogue
{
public:
    static QVector<SkinTokens> all();
    static SkinTokens byId(const QString &id);
    static QStringList ids();
    static QVariantMap toVariantMap(const SkinTokens &t);
};
