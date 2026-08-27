#pragma once

#include "platform/IPlatformServices.h"

#include <utility>

/// Injectable device id. Tests own the string so K21 cannot hide a second file.
class FakePlatformServices : public IPlatformServices
{
public:
    explicit FakePlatformServices(
        QString id = QStringLiteral("11111111-2222-4333-8444-555555555555"))
        : m_id(std::move(id))
    {
    }

    QString deviceId() const override { return m_id; }
    void setDeviceId(QString id) { m_id = std::move(id); }

private:
    QString m_id;
};
