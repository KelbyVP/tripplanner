#pragma once

#include "ArtworkTransport.h"

#include <QNetworkAccessManager>

class QNetworkReply;

/// Production HTTP transport. The only production type that includes Qt Network.
class QNetworkAssetTransport : public IAssetTransport
{
public:
    explicit QNetworkAssetTransport(int timeoutMs = 5000);
    ~QNetworkAssetTransport() override;

    ArtworkReply get(const QUrl &url, const QString &bearer) override;
    ArtworkReply post(const QUrl &url, const QString &bearer,
                      const QByteArray &json) override;
    void getAsync(const QUrl &url, const QString &bearer) override;
    void postAsync(const QUrl &url, const QString &bearer,
                   const QByteArray &json) override;
    AssetTransportSignals &notifier() override;

private:
    QNetworkReply *issue(bool isPost, const QUrl &url, const QString &bearer,
                         const QByteArray &json);
    ArtworkReply takeReply(QNetworkReply *reply);
    ArtworkReply exchange(bool isPost, const QUrl &url, const QString &bearer,
                          const QByteArray &json);
    void startAsync(bool isPost, const QUrl &url, const QString &bearer,
                    const QByteArray &json);

    AssetTransportSignals m_signals;
    QNetworkAccessManager m_nam;
    int m_timeoutMs;
};

using QNetworkArtworkTransport = QNetworkAssetTransport;
