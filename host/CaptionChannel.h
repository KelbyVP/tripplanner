#pragma once

#include "AssetDescriptor.h"
#include "IAssetTransport.h"

#include <QJsonObject>
#include <QString>
#include <functional>

class AssetChannel;

/// Hero-caption walk. The channel object still answers the public calls.
class CaptionChannel
{
public:
    explicit CaptionChannel(AssetChannel &owner) : m_owner(&owner) {}

    void ensureHeroCaption();
    QString captionState() const;
    bool isPolling() const;
    QString cachedText() const;
    void startCaption(const AssetJob &job);
    void loadCachedText();
    void persistCachedText();
    void tickCaption();
    void listCaptions(std::function<void(ArtworkReply)> done);
    void applyLiveCaption(const QJsonObject &live);
    void beginCaptionPoll();
    void endCaptionPoll();
    void createCaptionRequested();

private:
    AssetChannel *m_owner;
};
