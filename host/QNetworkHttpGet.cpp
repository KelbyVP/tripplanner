#include "QNetworkHttpGet.h"

#include <QFile>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QVariant>
#include <memory>

void QNetworkHttpGet::get(const QUrl &url, const Done &done)
{
    QNetworkRequest request(url);
    request.setRawHeader("Cache-Control", "no-cache");
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute,
                         QNetworkRequest::AlwaysNetwork);
    QNetworkReply *reply = m_nam.get(request);
    QObject::connect(reply, &QNetworkReply::finished, reply, [reply, done]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            if (done)
                done({}, reply->errorString());
            return;
        }
        if (done)
            done(reply->readAll(), {});
    });
}

void QNetworkHttpGet::download(const QUrl &url, QFile *file, const Progress &progress, const Done &done)
{
    QNetworkRequest request(url);
    request.setRawHeader("Cache-Control", "no-cache");
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute,
                         QNetworkRequest::AlwaysNetwork);
    QNetworkReply *reply = m_nam.get(request);
    m_activeDownload = reply;

    auto writeError = std::make_shared<QString>();
    const QPointer<QFile> safeFile(file);
    auto finishedOnce = std::make_shared<bool>(false);
    QObject::connect(reply, &QNetworkReply::readyRead, reply, [safeFile, reply, writeError, finishedOnce]() {
        if (!safeFile || *finishedOnce || !writeError->isEmpty())
            return;
        const QByteArray chunk = reply->readAll();
        if (chunk.isEmpty())
            return;
        if (safeFile->write(chunk) != chunk.size()) {
            *writeError = QStringLiteral("Disk write failed while saving file");
            reply->abort();
        }
    });
    QObject::connect(reply, &QNetworkReply::downloadProgress, reply,
                     [progress](qint64 received, qint64 total) {
                         if (progress)
                             progress(received, total);
                     });
    QObject::connect(reply, &QNetworkReply::finished, reply, [this, safeFile, reply, writeError, finishedOnce, done]() {
        if (*finishedOnce)
            return;
        *finishedOnce = true;
        if (m_activeDownload == reply)
            m_activeDownload = nullptr;
        if (safeFile && writeError->isEmpty() && reply->bytesAvailable() > 0) {
            const QByteArray chunk = reply->readAll();
            if (!chunk.isEmpty() && safeFile->write(chunk) != chunk.size())
                *writeError = QStringLiteral("Disk write failed while saving file");
        }
        reply->deleteLater();
        if (writeError->isEmpty() && safeFile) {
            const QVariant advertised = reply->header(QNetworkRequest::ContentLengthHeader);
            if (advertised.isValid()) {
                const qint64 expected = advertised.toLongLong();
                if (expected >= 0 && safeFile->size() != expected)
                    *writeError = QStringLiteral("Download ended before the full file arrived");
            }
        }
        if (!done)
            return;
        if (!writeError->isEmpty())
            done({}, *writeError);
        else if (reply->error() != QNetworkReply::NoError)
            done({}, reply->errorString());
        else
            done({}, {});
    });
}

void QNetworkHttpGet::cancelDownload()
{
    if (m_activeDownload) {
        QNetworkReply *reply = m_activeDownload;
        m_activeDownload = nullptr;
        reply->abort();
    }
}
