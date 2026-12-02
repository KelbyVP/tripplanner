#pragma once

#include <QString>
#include <QVector>

// The installed-version compare the update service used to own. Publish and
// the service both use major*10000 + minor*100 + patch.
namespace AppVersion {

inline QVector<int> segments(const QString &ver)
{
    QVector<int> segs;
    const QStringList parts = ver.split(QLatin1Char('.'));
    for (const QString &part : parts) {
        bool ok = false;
        const int val = part.toInt(&ok);
        if (ok)
            segs.append(val);
    }
    return segs;
}

inline int versionCodeFrom(const QString &version)
{
    const QVector<int> segs = segments(version);
    const int maj = segs.size() > 0 ? segs.at(0) : 0;
    const int minv = segs.size() > 1 ? segs.at(1) : 0;
    const int pat = segs.size() > 2 ? segs.at(2) : 0;
    return maj * 10000 + minv * 100 + pat;
}

inline bool isNewerVersion(const QString &remoteVer, const QString &currentVer)
{
    const QVector<int> remote = segments(remoteVer);
    const QVector<int> current = segments(currentVer);
    const int count = qMax(remote.size(), current.size());
    for (int i = 0; i < count; ++i) {
        const int remoteVal = i < remote.size() ? remote.at(i) : 0;
        const int currentVal = i < current.size() ? current.at(i) : 0;
        if (remoteVal > currentVal)
            return true;
        if (remoteVal < currentVal)
            return false;
    }
    return false;
}

inline bool isNewerVersionCode(int remoteCode, int currentCode)
{
    return remoteCode > currentCode;
}

} // namespace AppVersion
