#pragma once

#include <QString>

class StorageSource
{
public:
    virtual ~StorageSource() = default;
    virtual bool canAccept(qint64 bytes) const = 0;
    /// Video start at quality "smooth" | "standard". Default: same as canAccept(1).
    virtual bool canAcceptVideo(const QString &quality) const
    {
        Q_UNUSED(quality);
        return canAccept(1);
    }
    /// used/(used+free) >= 0.80 on the capture volume. Warn, do not refuse.
    virtual bool shouldWarn() const { return false; }
};
