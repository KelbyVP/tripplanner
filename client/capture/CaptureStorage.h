#pragma once

#include "capture/CaptureSources.h"

class CaptureStorage : public StorageSource
{
public:
    void setRoot(const QString &root);
    void setUsedFree(qint64 used, qint64 free);
    bool canAccept(qint64 bytes) const override;
    bool canAcceptVideo(const QString &quality) const override;
    bool shouldWarn() const override;

private:
    qint64 freeBytes() const;
    qint64 usedBytes() const;

    QString m_root;
    bool m_injected{false};
    qint64 m_used{0};
    qint64 m_free{0};
};
