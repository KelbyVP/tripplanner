#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

/// HTTP result. Transport never throws. status 0 means no HTTP response.
struct ArtworkReply
{
    int status = 0;
    QByteArray body;
    QString error;
};

/// Abstract GET/POST for the artwork channel. Tests inject a fake.
class ArtworkTransport
{
public:
    virtual ~ArtworkTransport();
    virtual ArtworkReply get(const QUrl &url, const QString &bearer) = 0;
    virtual ArtworkReply post(const QUrl &url, const QString &bearer,
                              const QByteArray &json) = 0;
};
