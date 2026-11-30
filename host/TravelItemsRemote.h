#pragma once

#include "IAssetTransport.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QUrl>

#include <functional>
#include <memory>

class AssetLoginPool;
class AssetReplyRouter;

/// trip_items reads and writes. The store keeps the local file; this type is
/// the only place that names the collection.
class TravelItemsRemote
{
public:
    TravelItemsRemote();
    ~TravelItemsRemote();

    void setTransport(IAssetTransport *transport);
    void setLoginPool(AssetLoginPool *pool);
    void setBaseUrl(const QString &baseUrl);
    void setIdentity(const QString &email, const QString &password);
    void setScopeId(const QString &scopeId);
    void setTripId(const QString &tripId);
    /// Full records URL. Tests point this at a local server; an empty value
    /// means the base URL's trip_items collection.
    void setRecordsUrlOverride(const QString &recordsUrl);

    bool hasEndpoint() const;

    void refresh(std::function<void(bool ok, const QString &error, const QJsonArray &items)> done);
    void push(const QJsonObject &body, const QString &id, bool isNew,
              std::function<void(bool ok, const QString &error)> done);
    void remove(const QString &id, std::function<void(bool ok, const QString &error)> done);

private:
    void withAuth(std::function<void(const QString &bearer, bool ok, const QString &error)> next);
    QUrl recordsRoot() const;
    QJsonObject written(const QJsonObject &body) const;

    IAssetTransport *m_transport{nullptr};
    AssetLoginPool *m_pool{nullptr};
    std::unique_ptr<AssetReplyRouter> m_router;
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QString m_scopeId;
    QString m_tripId{QStringLiteral("escape-2026")};
    QString m_recordsOverride;
};
