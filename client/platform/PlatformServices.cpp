#include "platform/IPlatformServices.h"

namespace {

const QString kStubDeviceId =
    QStringLiteral("8f3c0a1e-4b2d-4c1a-9e0f-7a6b5c4d3e2f");

class StubPlatformServices : public IPlatformServices
{
public:
    QString deviceId() const override { return kStubDeviceId; }
};

} // namespace

IPlatformServices *stubPlatformServices()
{
    static StubPlatformServices stub;
    return &stub;
}
