#include "QNetworkArtworkTransport.h"
#include "IAssetTransport.h"

#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>

QNetworkArtworkTransport::QNetworkArtworkTransport(int timeoutMs)
    : m_timeoutMs(timeoutMs)
{
    m_nam.setProxy(QNetworkProxy::NoProxy);
}

QNetworkArtworkTransport::~QNetworkArtworkTransport()
{
    m_dying = true;
    const auto inflight = m_inflight;
    m_inflight.clear();
    for (auto it = inflight.begin(); it != inflight.end(); ++it) {
        QNetworkReply *reply = it.value();
        reply->abort();
        QObject::disconnect(reply, nullptr, &m_nam, nullptr);
        reply->deleteLater();
    }
}

AssetTransportSignals *QNetworkArtworkTransport::transportSignals() const
{
    return &m_transportSignals;
}

QString QNetworkArtworkTransport::get(const QUrl &url, const QString &bearer)
{
    return exchange(QByteArrayLiteral("GET"), url, bearer, QByteArray());
}

QString QNetworkArtworkTransport::post(const QUrl &url, const QString &bearer,
                                       const QByteArray &json)
{
    return exchange(QByteArrayLiteral("POST"), url, bearer, json);
}

QString QNetworkArtworkTransport::getWithDevice(const QUrl &url, const QString &bearer,
                                                const QString &deviceId)
{
    if (!deviceId.trimmed().isEmpty())
        setDeviceId(deviceId);
    return exchange(QByteArrayLiteral("GET"), url, bearer, QByteArray(), deviceId);
}

QString QNetworkArtworkTransport::postWithDevice(const QUrl &url, const QString &bearer,
                                                 const QByteArray &json,
                                                 const QString &deviceId)
{
    if (!deviceId.trimmed().isEmpty())
        setDeviceId(deviceId);
    return exchange(QByteArrayLiteral("POST"), url, bearer, json, deviceId);
}

QString QNetworkArtworkTransport::patch(const QUrl &url, const QString &bearer,
                                        const QByteArray &json)
{
    return exchange(QByteArrayLiteral("PATCH"), url, bearer, json);
}

QString QNetworkArtworkTransport::destroy(const QUrl &url, const QString &bearer)
{
    return exchange(QByteArrayLiteral("DELETE"), url, bearer, QByteArray());
}

QString QNetworkArtworkTransport::exchange(const QByteArray &verb, const QUrl &url,
                                           const QString &bearer,
                                           const QByteArray &json,
                                           const QString &explicitDeviceId)
{
    QNetworkRequest req(url);
    req.setTransferTimeout(m_timeoutMs);
    if (!bearer.trimmed().isEmpty())
        req.setRawHeader("Authorization", QByteArray("Bearer ") + bearer.toUtf8());
    const QString dev = !explicitDeviceId.trimmed().isEmpty()
        ? explicitDeviceId.trimmed()
        : deviceId().trimmed();
    if (!dev.isEmpty())
        req.setRawHeader("X-TP-Device", dev.toUtf8());
    QNetworkReply *reply = nullptr;
    if (verb == QByteArrayLiteral("GET")) {
        reply = m_nam.get(req);
    } else {
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        if (verb == QByteArrayLiteral("POST"))
            reply = m_nam.post(req, json);
        else
            reply = m_nam.sendCustomRequest(req, verb, json);
    }

    const QString id = QStringLiteral("r%1").arg(++m_nextId);
    m_inflight.insert(id, reply);
    QObject::connect(reply, &QNetworkReply::finished, &m_nam,
                     [this, id, reply]() { onReplyFinished(id, reply); });
    return id;
}

void QNetworkArtworkTransport::onReplyFinished(const QString &id, QNetworkReply *reply)
{
    m_inflight.remove(id);
    if (m_dying) {
        reply->deleteLater();
        return;
    }

    ArtworkReply out;
    out.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->isOpen())
        out.body = reply->readAll();
    if (reply->error() != QNetworkReply::NoError && out.status == 0)
        out.error = reply->errorString();
    emit m_transportSignals.finished(id, out);
    reply->deleteLater();
}
