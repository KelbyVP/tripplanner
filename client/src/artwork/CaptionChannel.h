#pragma once

#include "ArtworkTransport.h"

#include <QDate>
#include <QJsonObject>
#include <QString>

/// Editor login and last-good hero caption text. Reuses ArtworkTransport.
class CaptionChannel
{
public:
    explicit CaptionChannel(ArtworkTransport &transport);
    ArtworkTransport &transport() const;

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
    QString lastError() const;
    QString token() const;
    QString subjectKey() const;
    QString dayId() const;

private:
    ArtworkTransport &m_transport;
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

    ArtworkReply listCaptions();
    void applyLiveRow(const QJsonObject &live);
    void beginPoll();
    void endPoll();
    void createRequested();
    void loadCachedText();
    void persistCachedText();
    static bool uniqueConflict(const ArtworkReply &reply);
};
