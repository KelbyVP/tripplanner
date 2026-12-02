#pragma once

#include <QDateTime>
#include <QString>
#include <functional>
#include <memory>

class AssetLogin;
class AssetReplyRouter;

/// One sign-in. The channel paints its own chrome from the result; this
/// posts the password grant and adopts the session.
struct AssetAuthRequest {
    AssetReplyRouter *router = nullptr;
    AssetLogin *login = nullptr;
    std::function<QDateTime()> now;
    QString baseUrl;
    QString email;
    QString password;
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
};
