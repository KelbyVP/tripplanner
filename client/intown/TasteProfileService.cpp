#include "TasteProfileService.h"
#include "JsonFileStore.h"
#include <QDir>
#include <QFile>
#include <QStandardPaths>

TasteProfileService::TasteProfileService(const QString &storageDir)
    : m_storageDir(storageDir)
{
    if (m_storageDir.isEmpty()) {
        m_storageDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/taste_profiles");
    }
    QDir().mkpath(m_storageDir);
}

QString TasteProfileService::storagePathFor(const QString &travelerId) const
{
    return m_storageDir + QStringLiteral("/") + travelerId + QStringLiteral(".json");
}

TasteProfile TasteProfileService::loadProfile(const QString &travelerId) const
{
    QJsonObject obj;
    if (JsonFileStore::read(storagePathFor(travelerId), &obj)) {
        return TasteProfile::fromJson(obj);
    }
    TasteProfile defaultProfile;
    defaultProfile.travelerId = travelerId;
    return defaultProfile;
}

bool TasteProfileService::saveProfile(const TasteProfile &profile)
{
    if (profile.travelerId.isEmpty()) {
        return false;
    }
    return JsonFileStore::write(storagePathFor(profile.travelerId), profile.toJson());
}

bool TasteProfileService::hasProfile(const QString &travelerId) const
{
    return QFile::exists(storagePathFor(travelerId));
}

QJsonObject TasteProfileService::exportTripInterests(const QString &travelerId) const
{
    TasteProfile p = loadProfile(travelerId);
    return p.toTripInterestsJson();
}

bool TasteProfileService::hasHardConflict(const QString &travelerId, const QStringList &candidateTags) const
{
    TasteProfile p = loadProfile(travelerId);
    return p.hasHardConflict(candidateTags);
}
