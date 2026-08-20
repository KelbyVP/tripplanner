#pragma once

#include "AssetReplyRouter.h"
#include "IAssetTransport.h"

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>
#include <functional>

class CaptionChannelSignals : public QObject
{
    Q_OBJECT
public:
    explicit CaptionChannelSignals(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

signals:
    void changed();
};

/// Editor login and last-good hero caption text. Reuses IAssetTransport.
class CaptionChannel
{
public:
    explicit CaptionChannel(IAssetTransport &transport);
    IAssetTransport &transport() const;
    CaptionChannelSignals *captionSignals() const;

    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setCacheRoot(const QString &path);
    void setVisibleDate(const QDate &date);
    void setPollIntervalMs(int ms);
    int pollIntervalMs() const;
    void setPollTimeoutMs(int ms);

    void ensureHeroCaption();
    void tick();

    QString captionState() const;
    QString cachedText() const;
    QString password() const;
    QString lastError() const;
    QString token() const;
    QString subjectKey() const;
    QString dayId() const;
    bool isBusy() const;
    bool isPolling() const;

private:
    IAssetTransport &m_transport;
    AssetReplyRouter m_router;
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QString m_cacheRoot;
    QDate m_visibleDate;
    int m_pollIntervalMs{5000};
    int m_pollTimeoutMs{900000};

    QString m_state;
    QString m_cachedText;
    QString m_lastError;
    QString m_token;
    QString m_userId;
    QString m_dayId;
    QString m_dayScope;
    QString m_subjectKey;
    bool m_polling{false};
    int m_pollElapsedMs{0};
    bool m_running{false};
    QVector<QDate> m_queue;
    QDate m_runningDate;
    mutable CaptionChannelSignals m_captionSignals;

    void notifyChanged();
    void resetPipeline();
    void pump();
    void finishChain();
    void startCaption(const QDate &date);
    void listCaptions(std::function<void(ArtworkReply)> done);
    void applyLiveRow(const QJsonObject &live);
    void beginPoll();
    void endPoll();
    void createRequested();
    void loadCachedText();
    void persistCachedText();
    static bool uniqueConflict(const ArtworkReply &reply);
};
