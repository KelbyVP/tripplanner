#pragma once

#include "ArtworkTransport.h"

#include <QNetworkAccessManager>

/// Production HTTP transport. The only production type that includes Qt Network.
class QNetworkArtworkTransport : public ArtworkTransport
{
public:
    explicit QNetworkArtworkTransport(int timeoutMs = 5000);
    ~QNetworkArtworkTransport() override;

    ArtworkReply get(const QUrl &url, const QString &bearer) override;
    ArtworkReply post(const QUrl &url, const QString &bearer,
                      const QByteArray &json) override;

private:
    ArtworkReply exchange(bool isPost, const QUrl &url, const QString &bearer,
                          const QByteArray &json);

    QNetworkAccessManager m_nam;
    int m_timeoutMs;
};
