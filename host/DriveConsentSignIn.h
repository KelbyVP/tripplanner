#pragma once

#include "capture/DriveSignIn.h"

#include <QString>

#include <functional>
#include <memory>

class DriveUploadTransport;
class DriveConsentSignIn;
class QTcpServer;

DriveConsentSignIn *driveConsentPending();
void setDriveConsentPending(DriveConsentSignIn *signIn);

struct DriveConsentConfig {
    std::function<bool(const QString &url)> openPage;
    bool useLoopbackServer{false};
};

int driveAuthRequestCode();
bool driveAuthRequestMatches(int received);
int driveGrantPollDelayMs(int attempt);

class DriveConsentSignIn final : public DriveSignIn
{
public:
    explicit DriveConsentSignIn(DriveUploadTransport *transport,
                                DriveConsentConfig config = {});
    ~DriveConsentSignIn() override;

    void startSignIn(const QString &scopeId,
                     const std::function<void(const QString &accountId,
                                              const QString &folderId,
                                              bool ok)> &completion) override;

    bool acceptRedirect(const QString &url);
    bool acceptLaunchUrl(const QString &url);
    quint16 loopbackPort() const { return m_loopbackPort; }

private:
    bool openConsentPage(const QString &url);
    QString startWindowsLoopbackListener();
    void stopWindowsLoopbackListener();

    DriveUploadTransport *m_transport;
    DriveConsentConfig m_config;
    std::unique_ptr<QTcpServer> m_loopbackServer;
    quint16 m_loopbackPort{0};
    std::function<void(const QString &accountId, const QString &folderId,
                       bool ok)> m_completion;
    bool m_pending{false};
    bool m_exchanging{false};
};
