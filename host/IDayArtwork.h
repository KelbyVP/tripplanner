#pragma once

#include <QDate>
#include <QString>

class AssetChannel;
class IPipelineLog;
class ITripRepository;
struct Occasion;

/// Artwork and caption calls for the visible day. Today talks to this.
/// The coordinator owns the channels and the poll timer.
class IDayArtwork
{
public:
    virtual ~IDayArtwork() = default;

    virtual void setRepository(ITripRepository *repo) = 0;
    virtual void setArtworkChannel(AssetChannel *channel) = 0;
    virtual void setCaptionChannel(AssetChannel *channel) = 0;
    virtual void setPipelineLog(IPipelineLog *log) = 0;
    virtual void setBaseUrl(const QString &url) = 0;
    virtual void setCacheFileUrl(const QString &url) = 0;

    virtual bool hasArtworkChannel() const = 0;
    virtual bool hasCaptionChannel() const = 0;
    virtual QString artworkState() const = 0;
    virtual void setArtworkState(const QString &state) = 0;
    virtual QString effectiveBaseUrl() const = 0;
    virtual QString cachedCaption() const = 0;
    virtual QString cacheFileUrl() const = 0;
    virtual QString channelPortName() const = 0;
    virtual QString channelCachedFileUrl() const = 0;
    virtual QString visibleHeroUrl() const = 0;
    virtual QString visibleHeroPort() const = 0;
    virtual QString resolvedOccasionUrl(const Occasion &occasion, const QDate &date) const = 0;

    virtual void ensurePostcard() = 0;
    virtual void ensureCaption() = 0;
    virtual void ensureSelectedOccasion(const Occasion *occasion) = 0;
    virtual void poll() = 0;
    virtual void logTodayHero(const QString &paintedHero) = 0;
};
