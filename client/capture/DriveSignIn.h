#pragma once

#include <QString>

#include <functional>

/// The Drive sign-in, abstract so the offer can start it without a socket,
/// exactly as the plan decides without one. The client tree refuses Qt
/// Network, so whatever opens the consent page lives behind this seam; tests
/// wire a fake that completes in-process. The completion carries the account
/// and folder the person consented to and whether the consent was good - the
/// token stays in the secret store, never crossing this seam (D12).
class DriveSignIn
{
public:
    virtual ~DriveSignIn() = default;

    virtual void startSignIn(const QString &scopeId,
                             const std::function<void(const QString &accountId,
                                                      const QString &folderId,
                                                      bool ok)> &completion) = 0;
};
