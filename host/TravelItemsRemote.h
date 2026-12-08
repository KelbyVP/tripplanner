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
    void setBearerFallback(std::function<QString()> fn);
    void setScopeId(const QString &scopeId);
    /// Scope for a create when the item and the override are both empty.
    /// `date` is the item date, YYYY-MM-DD. An empty result fails the create
    /// before any request.
    void setIdentityScope(std::function<QString(const QString &date)> source);
    void setTripId(const QString &tripId);
    QString tripId() const { return m_tripId; }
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

    AssetLoginPool *m_pool{nullptr};
    std::unique_ptr<AssetReplyRouter> m_router;
    QString m_baseUrl;
    QString m_email;
    QString m_password;
    QString m_scopeId;
    std::function<QString()> m_bearerFallback;
    std::function<QString(const QString &date)> m_identityScope;
    QString m_tripId{QStringLiteral("escape-2026")};
    QString m_recordsOverride;
};
