#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QUrl>

/// HTTP result. Transport never throws. status 0 means no HTTP response.
struct ArtworkReply
{
    int status;
    QByteArray body;
    QString error;
    ArtworkReply()
        : status(0)
    {
    }
};

class AssetTransportSignals : public QObject
{
    Q_OBJECT
public:
    explicit AssetTransportSignals(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

signals:
    void finished(QString requestId, ArtworkReply reply);
};

class IAssetTransport
{
public:
    virtual ~IAssetTransport() = default;

    /// Start a GET. Returns a request id. Never blocks. Never returns the body.
    virtual QString get(const QUrl &url, const QString &bearer) = 0;
    /// Start a POST. Same contract as get.
    virtual QString post(const QUrl &url, const QString &bearer,
                         const QByteArray &json) = 0;
    /// Start a PATCH. Same contract as post. Brief 17 K10: packing check-off.
    virtual QString patch(const QUrl &url, const QString &bearer,
                          const QByteArray &json) = 0;
    /// Start a DELETE. Same contract as get. Default does nothing so a
    /// transport that never removes a row stays compilable.
    virtual QString destroy(const QUrl &, const QString &) { return {}; }

    /// Optional registered device id propagated as `X-TP-Device` on sync calls.
    virtual void setDeviceId(const QString &deviceId) { m_deviceId = deviceId.trimmed(); }
    virtual QString deviceId() const { return m_deviceId; }

    /// Device-scoped GET/POST overloads. Default records the device id and
    /// forwards to `get`/`post` so fake transports remain source-compatible.
    virtual QString getWithDevice(const QUrl &url, const QString &bearer,
                                  const QString &deviceId)
    {
        if (!deviceId.trimmed().isEmpty())
            setDeviceId(deviceId);
        return get(url, bearer);
    }
    virtual QString postWithDevice(const QUrl &url, const QString &bearer,
                                   const QByteArray &json, const QString &deviceId)
    {
        if (!deviceId.trimmed().isEmpty())
            setDeviceId(deviceId);
        return post(url, bearer, json);
    }

    virtual AssetTransportSignals *transportSignals() const = 0;

protected:
    IAssetTransport() = default;
    IAssetTransport(const IAssetTransport &) = delete;
    IAssetTransport &operator=(const IAssetTransport &) = delete;

private:
    QString m_deviceId;
};

Q_DECLARE_METATYPE(ArtworkReply)
