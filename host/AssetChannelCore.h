#pragma once

#include "AssetDescriptor.h"
#include "IAssetTransport.h"

#include <QDate>
#include <QDateTime>
#include <QString>
#include <functional>

class AssetChannel;
class AssetChannelSignals;
struct AssetLogin;
class AssetLoginPool;
class IClock;
class IPipelineLog;

/// Session, login, and the job pump shared by the artwork and caption walks.
class AssetChannelCore
{
public:
    explicit AssetChannelCore(AssetChannel &owner) : m_owner(&owner) {}

    void setPipelineLog(IPipelineLog *log);
    void logStep(const QString &step, const QString &detail = QString()) const;
    IAssetTransport &transport() const;
    const AssetDescriptor &descriptor() const;
    AssetChannelSignals *channelSignals() const;
    AssetChannelSignals *captionSignals() const;
    void notifyChanged();
    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    bool hasCredentials() const;
    void setLoginPool(AssetLoginPool *pool);
    AssetLoginPool *loginPool() const;
    QString loginEmail() const;
    AssetLogin &loginState();
    void setClock(const IClock &clock);
    QDateTime now() const;
    void setPortTitle(const QString &title);
    void setVisibleDate(const QDate &date);
    void setCacheRoot(const QString &path);
    void setPollIntervalMs(int ms);
    int pollIntervalMs() const;
    void setPollTimeoutMs(int ms);
    void resetPipeline();
    void pump();
    void finishChain();
    void authenticateThen(bool affectHero, std::function<void(bool)> done);
    void lookupDayThen(std::function<void(bool)> done);
    void lookupDayFromJob( const AssetJob &job, std::function<void(bool, QString, QString, QString, QString)> done);
    QString lastError() const;
    QString password() const;
    QString token() const;

private:
    AssetChannel *m_owner;
};
