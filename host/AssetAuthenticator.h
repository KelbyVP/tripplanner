#pragma once

#include "AssetReplyRouter.h"

#include <kvp/auth/session.h>

#include <QDateTime>
#include <QString>
#include <functional>
#include <memory>

struct AssetLogin;

/// One sign-in or bearer JWT refresh.
struct AssetAuthRequest {
    AssetReplyRouter *router = nullptr;
    AssetLogin *login = nullptr;
    std::function<QDateTime()> now;
    QString baseUrl;
    QString email;
    QString password;
    bool bearerSession = false;
    int generation = 0;
    std::function<int()> generationNow;
    std::weak_ptr<int> alive;
    std::function<void(const QString &token, const QString &userId)> takeIdentity;
    std::function<void()> clearLocalToken;
    std::function<void(const QString &outcome, const QString &error)> paintFailure;
    std::function<void(bool)> done;
};

class AssetAuthenticator
{
public:
    static void signIn(AssetAuthRequest request);

    /// True when `token` carries a readable JWT `exp` within `marginSecs` of `now`
    /// (or already past `exp`). Opaque tokens without `exp` return false.
    static bool bearerNeedsRefresh(
        const QString &token,
        const QDateTime &now = QDateTime::currentDateTimeUtc(),
        int marginSecs = kvp::auth::AuthSession::kDefaultRefreshMarginSeconds);

    /// Calls `POST /api/collections/users/auth-refresh` with `Authorization: Bearer <currentToken>`
    /// (and `X-TP-Device` when configured on `router`), updates `OnboardingService::updateStoredAuthToken`,
    /// and delivers `(newToken, userId, httpStatus, error)`.
    static void refreshBearer(
        AssetReplyRouter &router,
        const QString &baseUrl,
        const QString &currentToken,
        std::function<void(const QString &newToken, const QString &userId,
                           int status, const QString &error)> done,
        AssetReplyRouter::Lifetime lifetime = AssetReplyRouter::Lifetime::Kept);
};
