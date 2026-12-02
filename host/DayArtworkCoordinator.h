#pragma once

#include "IDayArtwork.h"

#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>

class AssetChannel;
class AssetChannelSignals;
class IPipelineLog;
class ITripRepository;
struct DayRow;
struct Occasion;

/// Owns the artwork and caption channel calls and the poll timer Today used
/// to run itself. TodayArtworkController is this type.
class DayArtworkCoordinator : public QObject, public IDayArtwork
{
    Q_OBJECT

public:
    explicit DayArtworkCoordinator(QObject *parent = nullptr);

    /// heroSource() lives on Today. The log line reads it through this.
    void setPaintedHero(std::function<QString()> paintedHero);

    void setRepository(ITripRepository *repo) override;
    void setArtworkChannel(AssetChannel *channel) override;
    void setCaptionChannel(AssetChannel *channel) override;
    void setPipelineLog(IPipelineLog *log) override;
    void setBaseUrl(const QString &url) override;
    void setCacheFileUrl(const QString &url) override;

    bool hasArtworkChannel() const override;
    bool hasCaptionChannel() const override;
    QString artworkState() const override;
    void setArtworkState(const QString &state) override;
    QString effectiveBaseUrl() const override;
    QString cachedCaption() const override;
    QString cacheFileUrl() const override;
    QString channelPortName() const override;
    QString channelCachedFileUrl() const override;
    QString visibleHeroUrl() const override;
    QString visibleHeroPort() const override;
    QString resolvedOccasionUrl(const Occasion &occasion, const QDate &date) const override;

    void ensurePostcard() override;
    void ensureCaption() override;
    void ensureSelectedOccasion(const Occasion *occasion) override;
    void poll() override;
    void logTodayHero(const QString &paintedHero) override;

signals:
    void journalChanged();
    void artworkStateChanged();
    void detailChanged();

private:
    void onArtworkChannelChanged();
    void onCaptionChannelChanged();
    void rememberVisibleHero();
    void syncPollTimer();
    void prefetchOtherDays();
    QString dayListSignature() const;
    const DayRow *visibleDay() const;
    QString visiblePortName() const;

    std::function<QString()> m_paintedHero;
    ITripRepository *m_repo{nullptr};
    AssetChannel *m_channel{nullptr};
    IPipelineLog *m_log{nullptr};
    AssetChannelSignals *m_channelSignals{nullptr};
    AssetChannel *m_captions{nullptr};
    AssetChannelSignals *m_captionSignals{nullptr};
    QTimer m_pollTimer;
    QString m_cacheFileUrl;
    QString m_visibleHeroUrl;
    QString m_visibleHeroPort;
    QString m_baseUrl;
    QString m_artworkState{QStringLiteral("idle")};
    QString m_prefetchedSignature;
};

using TodayArtworkController = DayArtworkCoordinator;
