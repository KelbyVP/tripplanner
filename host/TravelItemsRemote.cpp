#include "TravelItemsRemote.h"

#include "AssetDescriptor.h"

#include "ArtworkEnsure.h"
#include "AssetLoginPool.h"
#include "AssetReplyRouter.h"

#include <kvp/auth/session.h>

#include <QDateTime>
#include <QJsonDocument>
#include <QUrlQuery>

#include <utility>

namespace {

bool failed(const ArtworkReply &reply, QString *why)
{
    if (reply.status != 0 && reply.status < 400)
        return false;
    if (why) {
        *why = reply.error.isEmpty() ? QStringLiteral("HTTP %1").arg(reply.status) : reply.error;
    }
    return true;
}

} // namespace

TravelItemsRemote::TravelItemsRemote() = default;

TravelItemsRemote::~TravelItemsRemote() = default;

void TravelItemsRemote::setTransport(IAssetTransport *transport)
{
    m_router.reset();
    if (transport)
        m_router = std::make_unique<AssetReplyRouter>(*transport);
}

void TravelItemsRemote::setLoginPool(AssetLoginPool *pool)
{
    m_pool = pool;
}

void TravelItemsRemote::setBaseUrl(const QString &baseUrl)
{
    m_baseUrl = baseUrl.trimmed();
}

void TravelItemsRemote::setIdentity(const QString &email, const QString &password)
{
    m_email = email.trimmed();
    m_password = password;
}

void TravelItemsRemote::setBearerFallback(std::function<QString()> fn)
{
    m_bearerFallback = std::move(fn);
}

void TravelItemsRemote::setScopeId(const QString &scopeId)
{
    m_scopeId = scopeId.trimmed();
}

void TravelItemsRemote::setIdentityScope(std::function<QString(const QString &date)> source)
{
    m_identityScope = std::move(source);
}

void TravelItemsRemote::setTripId(const QString &tripId)
{
    const QString trimmed = tripId.trimmed();
    if (!trimmed.isEmpty())
        m_tripId = trimmed;
}

void TravelItemsRemote::setRecordsUrlOverride(const QString &recordsUrl)
{
    m_recordsOverride = recordsUrl.trimmed();
}

bool TravelItemsRemote::hasEndpoint() const
{
    return !m_recordsOverride.isEmpty() || !m_baseUrl.isEmpty();
}

QUrl TravelItemsRemote::recordsRoot() const
{
    if (!m_recordsOverride.isEmpty())
        return QUrl(m_recordsOverride);
    return recordsUrl(QUrl(m_baseUrl), QStringLiteral("trip_items"));
}

QJsonObject TravelItemsRemote::written(const QJsonObject &body) const
{
    QJsonObject out = body;
    if (!m_tripId.isEmpty())
        out.insert(QStringLiteral("trip"), m_tripId);
    if (out.value(QStringLiteral("scope")).toString().isEmpty() && !m_scopeId.isEmpty())
        out.insert(QStringLiteral("scope"), m_scopeId);
    return out;
}

void TravelItemsRemote::withAuth(
    std::function<void(const QString &bearer, bool ok, const QString &error)> next)
{
    // No password: use the onboarded JWT fallback when present (and when not
    // pointed at an unauthenticated local test recordsUrl override); otherwise
    // an empty bearer goes out for local test servers.
    if (!m_pool || m_password.isEmpty() || m_baseUrl.isEmpty()) {
        const QString jwt = (m_recordsOverride.isEmpty() && m_bearerFallback)
            ? m_bearerFallback().trimmed()
            : QString();
        if (next)
            next(jwt, true, {});
        return;
    }

    AssetLogin &login = m_pool->loginFor(m_baseUrl, m_email, m_password);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    if (login.session.authenticated(now)) {
        if (next)
            next(login.session.token(now), true, {});
        return;
    }
    // refresh, push and remove each refuse a missing router before they get here.
    Q_ASSERT(m_router);

    if (!login.gate.join([&login, next](bool ok) {
            if (!next)
                return;
            if (!ok) {
                next({}, false,
                     login.error.isEmpty() ? QStringLiteral("login failed") : login.error);
                return;
            }
            next(login.session.token(QDateTime::currentDateTimeUtc()), true, {});
        }))
        return;

    QUrl authUrl(m_baseUrl);
    authUrl.setPath(QStringLiteral("/api/collections/users/auth-with-password"));
    QJsonObject body;
    body.insert(QStringLiteral("identity"), m_email);
    body.insert(QStringLiteral("password"), m_password);
    m_router->post(
        authUrl, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact),
        [this, &login](const ArtworkReply &auth) {
            if (auth.status == 0) {
                login.error = auth.error.isEmpty() ? QStringLiteral("login failed") : auth.error;
                login.gate.settle(false);
                return;
            }
            if (auth.status != 200) {
                login.session.clear();
                login.error = QStringLiteral("login failed");
                login.gate.settle(false);
                return;
            }
            const QJsonObject rec = QJsonDocument::fromJson(auth.body).object();
            const QString token = rec.value(QStringLiteral("token")).toString();
            const QString userId = rec.value(QStringLiteral("record")).toObject()
                                       .value(QStringLiteral("id")).toString();
            const kvp::Result<void> taken = login.session.adopt(
                token, kvp::auth::AuthIdentity{userId, m_email},
                kvp::auth::AuthMethod::Password, QDateTime::currentDateTimeUtc());
            if (!taken.ok()) {
                login.session.clear();
                login.error = QStringLiteral("login failed");
                login.gate.settle(false);
                return;
            }
            login.error.clear();
            login.gate.settle(true);
        },
        AssetReplyRouter::Lifetime::Kept);
}

void TravelItemsRemote::refresh(
    std::function<void(bool ok, const QString &error, const QJsonArray &items)> done)
{
    if (!hasEndpoint() || !m_router) {
        if (done)
            done(false, QStringLiteral("no endpoint"), {});
        return;
    }
    withAuth([this, done](const QString &bearer, bool ok, const QString &error) {
        if (!ok) {
            if (done)
                done(false, error, {});
            return;
        }
        QUrl url = recordsRoot();
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("filter"),
                           QStringLiteral("(trip=") + ArtworkEnsure::quoteFilter(m_tripId)
                               + QStringLiteral(")"));
        query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("500"));
        url.setQuery(query);
        m_router->get(url, bearer, [done](const ArtworkReply &reply) {
            QString why;
            if (failed(reply, &why)) {
                if (done)
                    done(false, why, {});
                return;
            }
            const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
            if (!doc.isObject()) {
                if (done)
                    done(false, QStringLiteral("invalid JSON payload"), {});
                return;
            }
            if (done)
                done(true, {}, doc.object().value(QStringLiteral("items")).toArray());
        });
    });
}

void TravelItemsRemote::push(const QJsonObject &body, const QString &id, bool isNew,
                             std::function<void(bool ok, const QString &error)> done)
{
    if (!hasEndpoint() || !m_router) {
        if (done)
            done(false, QStringLiteral("no endpoint"));
        return;
    }
    QJsonObject stamped = written(body);
    if (isNew && stamped.value(QStringLiteral("scope")).toString().isEmpty()) {
        const QString scope = m_identityScope
            ? m_identityScope(stamped.value(QStringLiteral("date")).toString()).trimmed()
            : QString();
        if (scope.isEmpty()) {
            if (done)
                done(false, QStringLiteral("scope is required"));
            return;
        }
        stamped.insert(QStringLiteral("scope"), scope);
    }
    withAuth([this, stamped, id, isNew, done](const QString &bearer, bool ok, const QString &error) {
        if (!ok) {
            if (done)
                done(false, error);
            return;
        }
        const QByteArray json = QJsonDocument(stamped).toJson(QJsonDocument::Compact);
        QUrl url = recordsRoot();
        auto finish = [done](const ArtworkReply &reply) {
            QString why;
            if (failed(reply, &why)) {
                if (done)
                    done(false, why);
                return;
            }
            if (done)
                done(true, {});
        };
        if (isNew) {
            m_router->post(url, bearer, json, finish);
            return;
        }
        url.setPath(url.path() + QLatin1Char('/') + id);
        m_router->patch(url, bearer, json, finish);
    });
}

void TravelItemsRemote::remove(const QString &id,
                               std::function<void(bool ok, const QString &error)> done)
{
    if (!hasEndpoint() || !m_router) {
        if (done)
            done(false, QStringLiteral("no endpoint"));
        return;
    }
    withAuth([this, id, done](const QString &bearer, bool ok, const QString &error) {
        if (!ok) {
            if (done)
                done(false, error);
            return;
        }
        QUrl url = recordsRoot();
        url.setPath(url.path() + QLatin1Char('/') + id);
        m_router->destroy(url, bearer, [done](const ArtworkReply &reply) {
            QString why;
            if (failed(reply, &why)) {
                if (done)
                    done(false, why);
                return;
            }
            if (done)
                done(true, {});
        });
    });
}
