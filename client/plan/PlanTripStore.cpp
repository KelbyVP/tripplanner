#include "plan/PlanTripStore.h"

#include "JsonFileStore.h"

#include <QDir>

namespace PlanTripStore {

namespace {

QString resolveFilePath(const QString &storageDir, const QString &fileName)
{
    const QString cleanDir = storageDir.trimmed();
    if (cleanDir.isEmpty() || fileName.trimmed().isEmpty())
        return {};
    return QDir(cleanDir).filePath(fileName.trimmed());
}

} // namespace

QJsonObject readTripSection(const QString &storageDir,
                            const QString &fileName,
                            const QString &tripId)
{
    const QString path = resolveFilePath(storageDir, fileName);
    const QString cleanTrip = tripId.trimmed();
    if (path.isEmpty() || cleanTrip.isEmpty())
        return {};
    QJsonObject root;
    if (!JsonFileStore::read(path, &root))
        return {};
    return root.value(QStringLiteral("trips")).toObject().value(cleanTrip).toObject();
}

bool writeTripSection(const QString &storageDir,
                      const QString &fileName,
                      const QString &tripId,
                      const QJsonObject &section)
{
    const QString path = resolveFilePath(storageDir, fileName);
    const QString cleanTrip = tripId.trimmed();
    if (path.isEmpty() || cleanTrip.isEmpty())
        return false;
    QJsonObject root;
    JsonFileStore::read(path, &root);
    QJsonObject trips = root.value(QStringLiteral("trips")).toObject();
    trips.insert(cleanTrip, section);
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("trips"), trips);
    return JsonFileStore::write(path, root);
}

QJsonArray readTripArray(const QString &storageDir,
                         const QString &fileName,
                         const QString &tripId)
{
    return readTripSection(storageDir, fileName, tripId)
        .value(QStringLiteral("items"))
        .toArray();
}

bool writeTripArray(const QString &storageDir,
                    const QString &fileName,
                    const QString &tripId,
                    const QJsonArray &items)
{
    QJsonObject section;
    section.insert(QStringLiteral("items"), items);
    return writeTripSection(storageDir, fileName, tripId, section);
}

} // namespace PlanTripStore
