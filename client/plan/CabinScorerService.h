#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

struct CabinCandidateInput {
    QString id;
    QString shipName;
    QString cabinNumber;
    int deck{12};
    QString zone;     // fore | mid_fore | mid | mid_aft | aft
    QString side;     // port | starboard
    QString category; // inside | oceanview | balcony | club_balcony | haven
    bool connectingDoor{false};
    bool travelingWithAdjoining{false};

    QJsonObject toJson() const;
    static CabinCandidateInput fromJson(const QJsonObject &obj);
};

struct CabinScoreReport {
    CabinCandidateInput candidate;
    int overallScore{0}; // 0..100
    QString verticalNoiseNote;
    QString motionNote;
    QString sightlineNote;
    QString proximityNote;
    QString acousticBleedNote;
    QStringList pros;
    QStringList cons;
};

class CabinScorerService
{
public:
    CabinScorerService() = default;

    void setStorageDir(const QString &storageDir);
    QString storageDir() const { return m_storageDir; }

    static QStringList supportedShips();
    static bool isKnownZone(const QString &zone);
    static bool isKnownSide(const QString &side);
    static bool isKnownCategory(const QString &category);

    static CabinScoreReport scoreCabin(const CabinCandidateInput &input);

    QString saveCandidate(const QString &tripId, const CabinCandidateInput &input);
    bool removeCandidate(const QString &tripId, const QString &id);
    QVector<CabinCandidateInput> candidates(const QString &tripId) const;
    QVector<CabinScoreReport> rankedReports(const QString &tripId) const;
    QString comparisonSummaryLine(const QString &tripId) const;

private:
    QString m_storageDir;
};
