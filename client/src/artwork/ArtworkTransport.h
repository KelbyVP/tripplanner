#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QUrl>

/// HTTP result. Transport never throws. status 0 means no HTTP response.
struct ArtworkReply
{
    int status = 0;
    QByteArray body;
    QString error;
};

/// QObject sibling of IAssetTransport. A fake stays a plain type.
class AssetTransportSignals : public QObject
{
    Q_OBJECT

public:
    explicit AssetTransportSignals(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

signals:
    void finished(const ArtworkReply &reply);
};

/// Abstract GET/POST for derived assets. Sync methods stay so existing
/// callers keep compiling. Async methods return at once and deliver
/// on notifier().
class IAssetTransport
{
public:
    virtual ~IAssetTransport();
    virtual ArtworkReply get(const QUrl &url, const QString &bearer) = 0;
    virtual ArtworkReply post(const QUrl &url, const QString &bearer,
                              const QByteArray &json) = 0;
    virtual void getAsync(const QUrl &url, const QString &bearer) = 0;
    virtual void postAsync(const QUrl &url, const QString &bearer,
                           const QByteArray &json) = 0;
    virtual AssetTransportSignals &notifier() = 0;
};

// MSVC rejects a using-alias as the destructor tag in ArtworkChannel.cpp
// (ArtworkTransport::~ArtworkTransport).
#define ArtworkTransport IAssetTransport
