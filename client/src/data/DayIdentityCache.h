#pragma once

#include "DayIdentity.h"

#include <QJsonObject>
#include <QString>

/// Interim last-good calendar on disk. LocalStoreRepository retires this
/// store at Phase 3 step 3.5. An older format version is a miss so a field
/// rename cannot paint stale names.
class DayIdentityCache
{
public:
    static constexpr int kFormatVersion = 1;

    /// Tests pass a temp path. Production passes AppDataLocation/days.
    explicit DayIdentityCache(const QString &root);

    /// True and fills out on a valid file. False is a miss. Never writes
    /// out on a miss, so a caller snapshot stays put.
    bool read(DayIdentitySnapshot *out) const;

    /// Writes server fields plus liveDate. False on reject or I/O fail.
    bool write(const DayIdentitySnapshot &snapshot);

    /// Server fields plus liveDate. No portTitle or dayNumber.
    static QJsonObject toServerJson(const DayIdentitySnapshot &snapshot);

    /// False is a miss. Projects so Halifax is day 3 after a read.
    static bool fromServerJson(const QJsonObject &obj, DayIdentitySnapshot *out);

private:
    QString m_root;
};
