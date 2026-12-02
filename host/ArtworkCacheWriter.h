#pragma once

#include <QHash>
#include <QJsonObject>
#include <QString>

/// The one writer of an artwork cache url and of a pending create. The
/// state machine decides; this records.
class ArtworkCacheWriter
{
public:
    static void remember(QHash<QString, QString> &cachedByKey, const QString &key,
                         const QString &fileUrl);
    /// No-op when the root or the subject is empty. Returns whether a row
    /// was queued.
    static bool enqueuePending(const QString &cacheRoot, const QString &collection,
                               const QString &subjectId, const QString &role,
                               const QString &scope, const QString &subjectKey);
};
