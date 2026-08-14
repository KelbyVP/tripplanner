#include "QNetworkArtworkTransport.h"

#include <QEventLoop>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>

QNetworkArtworkTransport::QNetworkArtworkTransport(int timeoutMs)
    : m_timeoutMs(timeoutMs)
{
    m_nam.setProxy(QNetworkProxy::NoProxy);
}

QNetworkArtworkTransport::~QNetworkArtworkTransport() = default;

ArtworkReply QNetworkArtworkTransport::get(const QUrl &url, const QString &bearer)
{
    return exchange(false, url, bearer, QByteArray());
}

ArtworkReply QNetworkArtworkTransport::post(const QUrl &url, const QString &bearer,
                                            const QByteArray &json)
{
    return exchange(true, url, bearer, json);
}

ArtworkReply QNetworkArtworkTransport::exchange(bool isPost, const QUrl &url,
                                                const QString &bearer,
                                                const QByteArray &json)
{
    QNetworkRequest req(url);
    req.setTransferTimeout(m_timeoutMs);
    req.setRawHeader("Authorization", QByteArray("Bearer ") + bearer.toUtf8());
    QNetworkReply *reply = nullptr;
    if (isPost) {
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        reply = m_nam.post(req, json);
    } else {
        reply = m_nam.get(req);
    }

    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    ArtworkReply out;
    out.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->isOpen())
        out.body = reply->readAll();
    if (reply->error() != QNetworkReply::NoError && out.status == 0)
        out.error = reply->errorString();
    delete reply;
    return out;
}
