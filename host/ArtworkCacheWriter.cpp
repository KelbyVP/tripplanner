#include "ArtworkCacheWriter.h"

#include "ArtworkCache.h"

void ArtworkCacheWriter::remember(QHash<QString, QString> &cachedByKey, const QString &key,
                                  const QString &fileUrl)
{
    cachedByKey.insert(key, fileUrl);
}

bool ArtworkCacheWriter::enqueuePending(const QString &cacheRoot, const QString &collection,
                                        const QString &subjectId, const QString &role,
                                        const QString &scope, const QString &subjectKey)
{
    if (cacheRoot.isEmpty() || subjectKey.isEmpty() || subjectId.isEmpty())
        return false;
    QJsonObject request;
    request.insert(QStringLiteral("subject_collection"),
                   collection.isEmpty() ? QStringLiteral("days") : collection);
    request.insert(QStringLiteral("subject_id"), subjectId);
    request.insert(QStringLiteral("role"), role.isEmpty() ? QStringLiteral("postcard") : role);
    request.insert(QStringLiteral("scope"), scope);
    request.insert(QStringLiteral("subject_key"), subjectKey);
    ArtworkCache cache(cacheRoot);
    cache.enqueuePending(request);
    return true;
}
