#include "capture/CaptureStorage.h"

#include <QDir>
#include <QStorageInfo>

namespace {

const qint64 kMinFree = 50LL * 1024 * 1024;
const qint64 kHeadroom = 200LL * 1024 * 1024;
const qint64 kSmoothBudget = 360000000;
const qint64 kStandardBudget = 202500000;

qint64 videoBudget(const QString &quality)
{
    if (quality == QLatin1String("standard"))
        return kStandardBudget;
    return kSmoothBudget;
}

} // namespace

void CaptureStorage::setRoot(const QString &root)
{
    m_root = root;
}

void CaptureStorage::setUsedFree(qint64 used, qint64 free)
{
    m_injected = true;
    m_used = used;
    m_free = free;
}

qint64 CaptureStorage::freeBytes() const
{
    if (m_injected)
        return m_free;
    QStorageInfo info(m_root.isEmpty() ? QDir::rootPath() : m_root);
    return info.bytesFree();
}

qint64 CaptureStorage::usedBytes() const
{
    if (m_injected)
        return m_used;
    QStorageInfo info(m_root.isEmpty() ? QDir::rootPath() : m_root);
    const qint64 total = info.bytesTotal();
    const qint64 free = info.bytesFree();
    if (total <= 0)
        return 0;
    return qMax(qint64(0), total - free);
}

bool CaptureStorage::canAccept(qint64 bytes) const
{
    const qint64 free = freeBytes();
    if (free < kMinFree)
        return false;
    if (bytes > 0 && free < bytes)
        return false;
    return true;
}

bool CaptureStorage::canAcceptVideo(const QString &quality) const
{
    const qint64 free = freeBytes();
    if (free < kMinFree)
        return false;
    return free >= videoBudget(quality) + kHeadroom;
}

bool CaptureStorage::shouldWarn() const
{
    const qint64 used = usedBytes();
    const qint64 free = freeBytes();
    const qint64 total = used + free;
    if (total <= 0)
        return false;
    return double(used) / double(total) >= 0.80;
}
