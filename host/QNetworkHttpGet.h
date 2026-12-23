#pragma once

#include "platform/IHttpGet.h"

#include <QNetworkAccessManager>
#include <QPointer>

class QNetworkReply;

class QNetworkHttpGet final : public IHttpGet
{
public:
    void get(const QUrl &url, const Done &done) override;
    void download(const QUrl &url, QFile *file, const Progress &progress, const Done &done) override;
    void cancelDownload();

private:
    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_activeDownload;
};
