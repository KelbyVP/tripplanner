#pragma once

#include "AssetDescriptor.h"

#include <QDate>
#include <QString>

class AssetChannel;

/// Postcard and occasion-plate walk. The channel object still answers the public calls.
class ArtworkChannel
{
public:
    explicit ArtworkChannel(AssetChannel &owner) : m_owner(&owner) {}

    void bindHeroHost();
    void bindPrefetchHost();
    void onEnsureFinished();
    void ensurePostcard();
    void prefetchPostcard();
    void startJob(const AssetJob &job);
    void startHero(const AssetJob &job);
    void startPrefetchHero(const AssetJob &job);
    void startOccasion(const AssetJob &job);
    void startPrefetchOccasionList(const AssetJob &job);
    void startRetryPending();
    void tick();
    QString ensureOccasion(const QString &occasionId, const QString &dayId, const QDate &date, const QString &start, const QString &label, const QString &scope);
    void prefetchDayOccasions();
    void retryPending();
    QString artworkState() const;
    bool isBusy() const;
    QString cachedFileUrl() const;
    QString cachedFileUrlFor(const QString &subjectKey) const;
    QString cachedFileUrlForOccasion(const QDate &date, const QString &start, const QString &label) const;
    QString cachedFileUrlForDayOccasion(int index) const;
    QString country() const;
    QString portName() const;
    QString dayId() const;
    QString dayScope() const;
    QString subjectKey() const;
    QString role() const;
    QString subjectCollection() const;

private:
    AssetChannel *m_owner;
};
