#pragma once

#include <QObject>

/// What this device can do, named per capability.
///
/// ActionRegistry reads the keyboard answer through this seam.
/// PlatformCapabilities is the production object. A caller passes its own
/// object when it needs the other answer, so the production type has no setter.
class ICapabilities : public QObject
{
    Q_OBJECT

public:
    explicit ICapabilities(QObject *parent = nullptr)
        : QObject(parent)
    {
    }

    ~ICapabilities() override = default;

    virtual bool hasCamera() const = 0;
    virtual bool hasKeyboard() const = 0;
    virtual bool ownsWholeScreen() const = 0;

signals:
    void capabilitiesChanged();
};
