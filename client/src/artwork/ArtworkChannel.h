#pragma once

#include "ArtworkTransport.h"

#include <QJsonObject>
#include <QString>
#include <QUrl>

/// Editor login, day lookup, live-art skip, and file download.
class ArtworkChannel
{
public:
    explicit ArtworkChannel(ArtworkTransport &transport);
    ArtworkTransport &transport() const;

    void setBaseUrl(const QString &url);
    void setEmail(const QString &email);
    void setPassword(const QString &password);
    void setPortTitle(const QString &title);
    void setCacheRoot(const QString &path);
    void setPollIntervalMs(int ms);
    int pollIntervalMs() const;
    void setPollTimeoutMs(int ms);

    void ensurePostcard();
    /// One poll step. Tests call this. A later stage can drive it from a timer.
    void tick();

    QString artworkState() const;
    QString cachedFileUrl() const;
    QString lastError() const;
    QString password() const;
    QString token() const;
    QString country() const;
    QString portName() const;
    QString dayId() const;
    QString dayScope() const;
    QString subjectKey() const;

private:
    ArtworkTransport &m_transport;
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QString m_portTitle;
    QString m_cacheRoot;
    int m_pollIntervalMs{5000};
    int m_pollTimeoutMs{900000};

    QString m_state;
    QString m_cachedFileUrl;
    QString m_lastError;
    QString m_token;
    QString m_country;
    QString m_portName;
    QString m_dayId;
    QString m_dayScope;
    QString m_subjectKey;
    QString m_userId;
    bool m_polling{false};
    int m_pollElapsedMs{0};

    ArtworkReply listArtworks();
    void applyLiveRow(const QJsonObject &live);
    void beginPoll();
    void endPoll();
    void createRequested();
    static bool uniqueConflict(const ArtworkReply &reply);
};
