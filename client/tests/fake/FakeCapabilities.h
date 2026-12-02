#pragma once

#include "platform/ICapabilities.h"
#include "platform/PlatformCapabilities.h"

/// Capability answers a test owns. PlatformCapabilities reads this machine
/// and has no setter; this object is what a test passes in.
class FakeCapabilities : public ICapabilities
{
public:
    explicit FakeCapabilities(QObject *parent = nullptr)
        : FakeCapabilities(PlatformDefaults{}, parent)
    {
    }

    explicit FakeCapabilities(PlatformDefaults defaults, QObject *parent = nullptr)
        : ICapabilities(parent)
        , m_now(defaults)
        , m_defaults(defaults)
    {
    }

    bool hasCamera() const override { return m_now.hasCamera; }
    bool hasKeyboard() const override { return m_now.hasKeyboard; }
    bool ownsWholeScreen() const override { return m_now.ownsWholeScreen; }

    void setHasCamera(bool value) { assign(m_now.hasCamera, value); }
    void setHasKeyboard(bool value) { assign(m_now.hasKeyboard, value); }
    void setOwnsWholeScreen(bool value) { assign(m_now.ownsWholeScreen, value); }

    /// Puts back the answers this object was built with. A repeat of those
    /// answers is not a change and does not emit.
    void reset()
    {
        if (m_now.hasCamera == m_defaults.hasCamera
            && m_now.hasKeyboard == m_defaults.hasKeyboard
            && m_now.ownsWholeScreen == m_defaults.ownsWholeScreen) {
            return;
        }
        m_now = m_defaults;
        emit capabilitiesChanged();
    }

private:
    void assign(bool &slot, bool value)
    {
        if (slot == value)
            return;
        slot = value;
        emit capabilitiesChanged();
    }

    PlatformDefaults m_now;
    PlatformDefaults m_defaults;
};
