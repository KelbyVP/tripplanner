#pragma once

#include "IAssetTransport.h"

#include <QHash>
#include <QNetworkAccessManager>

class QNetworkReply;

/// Production HTTP transport. The only production type that includes Qt Network.
class QNetworkArtworkTransport : public IAssetTransport
{
public:
    explicit QNetworkArtworkTransport(int timeoutMs = 5000);
    ~QNetworkArtworkTransport() override;

    QString get(const QUrl &url, const QString &bearer) override;
    QString post(const QUrl &url, const QString &bearer,
                 const QByteArray &json) override;
    QString getWithDevice(const QUrl &url, const QString &bearer,
                          const QString &deviceId) override;
    QString postWithDevice(const QUrl &url, const QString &bearer,
                           const QByteArray &json, const QString &deviceId) override;
    QString patch(const QUrl &url, const QString &bearer,
                  const QByteArray &json) override;
    QString destroy(const QUrl &url, const QString &bearer) override;
    AssetTransportSignals *transportSignals() const override;

private:
    QString exchange(const QByteArray &verb, const QUrl &url, const QString &bearer,
                     const QByteArray &json, const QString &explicitDeviceId = QString());
    void onReplyFinished(const QString &id, QNetworkReply *reply);

    QNetworkAccessManager m_nam;
    mutable AssetTransportSignals m_transportSignals;
    QHash<QString, QNetworkReply *> m_inflight;
    int m_timeoutMs;
    int m_nextId{0};
    bool m_dying{false};
};
