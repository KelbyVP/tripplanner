#include "AssetAuthenticator.h"

#include "AssetLoginPool.h"
#include "AssetReplyRouter.h"
#include "ReplyJson.h"

#include <kvp/auth/session.h>

#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace {

const QString kFailed = QStringLiteral("failed");
const QString kOffline = QStringLiteral("offline");

} // namespace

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

    // Defect D-16. One login in the air per identity. A waiter adopts that
    // result as its own bearer and, only when it asked, its hero chrome.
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
