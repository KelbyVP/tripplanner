#pragma once

#include "ITripRepository.h"
#include "capture/CaptureIndex.h"
#include "memories/JournalService.h"

#include <QDate>
#include <QHash>
#include <QString>
#include <QVector>

struct ResurfacedMemory {
    bool available{false};
    bool isPreview{false};
    QString dayDate;
    QString placeName;
    QString headline;
    QString journalSnippet;
    QString heroCaptureId;
    QString heroRelativePath;
    int matchCount{0};
};

struct TripRetrospective {
    QString tripKey;
    QString spendReflection;
    QString unwornItemsNote;
    QString topExcursions;
    QString cabinVerdict;
    QString cashNote;
    QString lessonsLearned;
    QString updatedAt;
};

class RetrospectiveService
{
public:
    explicit RetrospectiveService(const QString &storageRoot = {});

    void setStorageRoot(const QString &storageRoot);
    QString storageRoot() const { return m_storageRoot; }
    QString retrospectiveFilePath() const;
    QString defaultsFilePath() const;

    ResurfacedMemory resurface(const QDate &today,
                               const CaptureIndex *index,
                               const ITripRepository *repo = nullptr,
                               const JournalService *journals = nullptr,
                               bool previewWhenCurrent = false) const;

    TripRetrospective retrospectiveForTrip(const QString &tripKey = QStringLiteral("active")) const;
    bool saveRetrospective(const TripRetrospective &retro);
    bool saveNextTripDefaults(const TripRetrospective &retro);
    TripRetrospective loadNextTripDefaults() const;
    bool hasNextTripDefaults() const;

private:
    void ensureLoaded() const;
    bool persist() const;

    QString m_storageRoot;
    mutable bool m_loaded{false};
    mutable QHash<QString, TripRetrospective> m_byTrip;
    mutable TripRetrospective m_inMemoryDefaults;
    mutable bool m_hasInMemoryDefaults{false};
};
