#include "AssetAuthenticator.h"

#include "AssetLoginPool.h"
#include "AssetReplyRouter.h"
#include "OnboardingService.h"
#include "ReplyJson.h"

#include <kvp/auth/session.h>

#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace {

const QString kFailed = QStringLiteral("failed");
const QString kOffline = QStringLiteral("offline");

} // namespace

bool AssetAuthenticator::bearerNeedsRefresh(const QString &token, const QDateTime &now,
                                            int marginSecs)
{
    const QString trimmed = token.trimmed();
    if (trimmed.isEmpty())
        return false;
    const std::optional<qint64> exp = kvp::auth::TokenExpirySeconds(trimmed);
    if (!exp.has_value())
        return false;
    const QDateTime effectiveNow = now.isValid() ? now : QDateTime::currentDateTimeUtc();
    const int clampedMargin = marginSecs < 0 ? 0 : marginSecs;
    return effectiveNow.toSecsSinceEpoch() >= (*exp - clampedMargin);
}

void AssetAuthenticator::refreshBearer(
    AssetReplyRouter &router, const QString &baseUrl, const QString &currentToken,
    std::function<void(const QString &newToken, const QString &userId,
                       int status, const QString &error)> done,
    AssetReplyRouter::Lifetime lifetime)
{
    const QString trimmedBase = baseUrl.trimmed();
    const QString trimmedToken = currentToken.trimmed();
    if (trimmedBase.isEmpty() || trimmedToken.isEmpty()) {
        if (done)
            done(QString(), QString(), 401, QStringLiteral("missing bearer token"));
        return;
    }

    QUrl refreshUrl(trimmedBase);
    refreshUrl.setPath(QStringLiteral("/api/collections/users/auth-refresh"));
    router.post(
        refreshUrl, trimmedToken, QByteArrayLiteral("{}"),
        [done](const ArtworkReply &reply) {
            if (reply.status == 0) {
                if (done)
                    done(QString(), QString(), 0, reply.error);
                return;
            }
            if (reply.status != 200) {
                if (done)
                    done(QString(), QString(), reply.status,
                         reply.error.isEmpty() ? QStringLiteral("token refresh failed")
                                               : reply.error);
                return;
            }
            const QJsonObject rec = objectOf(reply);
            const QString newToken = rec.value(QStringLiteral("token")).toString().trimmed();
            const QString userId = rec.value(QStringLiteral("record")).toObject()
                                       .value(QStringLiteral("id")).toString().trimmed();
            if (newToken.isEmpty()) {
                if (done)
                    done(QString(), QString(), 500, QStringLiteral("empty refreshed token"));
                return;
            }
            QString storeError;
            if (!OnboardingService::updateStoredAuthToken(newToken, &storeError)) {
                if (done) {
                    done(QString(), userId, 500,
                         storeError.isEmpty()
                             ? QStringLiteral("could not store refreshed login token")
                             : storeError);
                }
                return;
            }
            if (done)
                done(newToken, userId, 200, QString());
        },
        lifetime);
}

void AssetAuthenticator::signIn(AssetAuthRequest request)
{
    AssetLogin *const login = request.login;
    if (!login || !request.router)
        return;
    const QDateTime now = request.now ? request.now() : QDateTime();
    if (login->session.authenticated(now)) {
        if (request.takeIdentity)
            request.takeIdentity(login->session.token(now), login->session.userId());
        if (request.done)
            request.done(true);
        return;
    }

    const int generation = request.generation;
    const std::weak_ptr<int> alive = request.alive;
    auto adopt = [request, login, generation, alive](bool ok) {
        if (alive.expired())
            return;
        if (request.generationNow && request.generationNow() != generation)
            return;
        const QDateTime at = request.now ? request.now() : QDateTime();
        if (request.takeIdentity)
            request.takeIdentity(login->session.token(at), login->session.userId());
        if (!ok && request.paintFailure)
            request.paintFailure(login->outcome, login->error);
        if (request.done)
            request.done(ok);
    };
    if (!login->gate.join(adopt))
        return;

    if (request.clearLocalToken)
        request.clearLocalToken();

    const bool isBearer = request.bearerSession
        || request.password == QLatin1String("__tp_jwt_bearer__")
        || login->session.method() == kvp::auth::AuthMethod::InviteRedemption
        || (request.password.isEmpty() && !login->refreshableBearer.isEmpty());

    if (isBearer) {
        QString candidate = login->refreshableBearer.trimmed();
        if (candidate.isEmpty())
            candidate = OnboardingService::storedAuthToken();
        if (candidate.isEmpty()) {
            login->session.clear();
            login->outcome = kFailed;
            login->error = QStringLiteral("login failed");
            login->gate.settle(false);
            return;
        }
        refreshBearer(
            *request.router, request.baseUrl, candidate,
            [login, email = request.email, nowFn = request.now](
                const QString &newToken, const QString &userId, int status, const QString &err) {
                const QDateTime at = nowFn ? nowFn() : QDateTime();
                if (status == 0) {
                    login->outcome = kOffline;
                    login->error = err;
                    login->gate.settle(false);
                    return;
                }
                if (status != 200 || newToken.isEmpty()) {
                    login->session.clear();
                    login->refreshableBearer.clear();
                    login->outcome = kFailed;
                    login->error = QStringLiteral("login failed");
                    login->gate.settle(false);
                    return;
                }
                const QString resolvedUser = !userId.isEmpty() ? userId : login->bearerUserId;
                const kvp::Result<void> taken = login->session.adopt(
                    newToken, kvp::auth::AuthIdentity{resolvedUser, email},
                    kvp::auth::AuthMethod::InviteRedemption, at);
                if (!taken.ok()) {
                    login->session.clear();
                    login->outcome = kFailed;
                    login->error = QStringLiteral("login failed");
                    login->gate.settle(false);
                    return;
                }
                login->refreshableBearer = newToken;
                if (!resolvedUser.isEmpty())
                    login->bearerUserId = resolvedUser;
                login->outcome.clear();
                login->error.clear();
                login->gate.settle(true);
            },
            AssetReplyRouter::Lifetime::Kept);
        return;
    }

    QUrl authUrl(request.baseUrl);
    authUrl.setPath(QStringLiteral("/api/collections/users/auth-with-password"));
    QJsonObject body;
    body.insert(QStringLiteral("identity"), request.email);
    body.insert(QStringLiteral("password"), request.password);
    request.router->post(
        authUrl, QString(), QJsonDocument(body).toJson(QJsonDocument::Compact),
        [login, email = request.email, nowFn = request.now](const ArtworkReply &auth) {
            const QDateTime at = nowFn ? nowFn() : QDateTime();
            if (auth.status == 0) {
                login->outcome = kOffline;
                login->error = auth.error;
                login->gate.settle(false);
                return;
            }
            if (auth.status != 200) {
                login->session.clear();
                login->outcome = kFailed;
                login->error = QStringLiteral("login failed");
                login->gate.settle(false);
                return;
            }
            const QJsonObject rec = objectOf(auth);
            const QString token = rec.value(QStringLiteral("token")).toString();
            const QString userId = rec.value(QStringLiteral("record")).toObject()
                                       .value(QStringLiteral("id")).toString();
            const kvp::Result<void> taken = login->session.adopt(
                token, kvp::auth::AuthIdentity{userId, email},
                kvp::auth::AuthMethod::Password, at);
            if (!taken.ok()) {
                login->session.clear();
                login->outcome = kFailed;
                login->error = QStringLiteral("login failed");
                login->gate.settle(false);
                return;
            }
            login->outcome.clear();
            login->error.clear();
            login->gate.settle(true);
        },
        AssetReplyRouter::Lifetime::Kept);
}
