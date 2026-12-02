#include "QNetworkHttpGet.h"

#include <QFile>
#include <QNetworkReply>
#include <QNetworkRequest>

void QNetworkHttpGet::get(const QUrl &url, const Done &done)
{
    QNetworkReply *reply = m_nam.get(QNetworkRequest(url));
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
    QNetworkReply *reply = m_nam.get(QNetworkRequest(url));
    QObject::connect(reply, &QNetworkReply::readyRead, reply, [file, reply]() {
        if (file)
            file->write(reply->readAll());
    });
    QObject::connect(reply, &QNetworkReply::downloadProgress, reply,
                     [progress](qint64 received, qint64 total) {
                         if (progress)
                             progress(received, total);
                     });
    QObject::connect(reply, &QNetworkReply::finished, reply, [reply, done]() {
        reply->deleteLater();
        if (!done)
            return;
        if (reply->error() != QNetworkReply::NoError)
            done({}, reply->errorString());
        else
            done({}, {});
    });
}
