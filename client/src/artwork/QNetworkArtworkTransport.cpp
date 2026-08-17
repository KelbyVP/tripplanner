#include "QNetworkArtworkTransport.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QThread>

QNetworkAssetTransport::QNetworkAssetTransport(int timeoutMs)
    : m_timeoutMs(timeoutMs)
{
    m_nam.setProxy(QNetworkProxy::NoProxy);
}

QNetworkAssetTransport::~QNetworkAssetTransport() = default;

AssetTransportSignals &QNetworkAssetTransport::notifier()
{
    return m_signals;
}

ArtworkReply QNetworkAssetTransport::get(const QUrl &url, const QString &bearer)
{
    return exchange(false, url, bearer, QByteArray());
}

ArtworkReply QNetworkAssetTransport::post(const QUrl &url, const QString &bearer,
                                          const QByteArray &json)
{
    return exchange(true, url, bearer, json);
}

void QNetworkAssetTransport::getAsync(const QUrl &url, const QString &bearer)
{
    startAsync(false, url, bearer, QByteArray());
}

void QNetworkAssetTransport::postAsync(const QUrl &url, const QString &bearer,
                                       const QByteArray &json)
{
    startAsync(true, url, bearer, json);
}

QNetworkReply *QNetworkAssetTransport::issue(bool isPost, const QUrl &url,
                                             const QString &bearer,
                                             const QByteArray &json)
{
    QNetworkRequest req(url);
    req.setTransferTimeout(m_timeoutMs);
    req.setRawHeader("Authorization", QByteArray("Bearer ") + bearer.toUtf8());
    if (isPost) {
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        return m_nam.post(req, json);
    }
    return m_nam.get(req);
}

ArtworkReply QNetworkAssetTransport::takeReply(QNetworkReply *reply)
{
    ArtworkReply out;
    out.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->isOpen())
        out.body = reply->readAll();
    if (reply->error() != QNetworkReply::NoError && out.status == 0)
        out.error = reply->errorString();
    reply->deleteLater();
    return out;
}

ArtworkReply QNetworkAssetTransport::exchange(bool isPost, const QUrl &url,
                                              const QString &bearer,
                                              const QByteArray &json)
{
    QNetworkReply *reply = issue(isPost, url, bearer, json);
    // A nested exec() would drain the click that started this call
    // and drop the original gesture.
    while (!reply->isFinished()) {
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        if (!reply->isFinished())
            QThread::msleep(1);
    }
    return takeReply(reply);
}

void QNetworkAssetTransport::startAsync(bool isPost, const QUrl &url,
                                        const QString &bearer,
                                        const QByteArray &json)
{
    QNetworkReply *reply = issue(isPost, url, bearer, json);
    QObject::connect(reply, &QNetworkReply::finished, &m_signals, [this, reply]() {
        emit m_signals.finished(takeReply(reply));
    });
}
