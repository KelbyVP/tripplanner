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

    qint64 monotonicMs() const override { return m_monoMs; }
    void setMonotonicMs(qint64 ms) { m_monoMs = ms; }

    QString bootId() const override { return m_bootId; }
    void setBootId(QString id) { m_bootId = std::move(id); }

private:
    QString m_id;
    qint64 m_monoMs{0};
    QString m_bootId{QStringLiteral("boot-test")};
};
