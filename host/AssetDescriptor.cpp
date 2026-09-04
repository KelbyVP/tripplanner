#include "AssetDescriptor.h"

#include "ArtworkEnsure.h"
#include "store/DeviceSchema.h"
#include "store/DeviceStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace {

QString imageName(const QJsonObject &row)
{
    const QJsonValue img = row.value(QStringLiteral("image"));
    if (img.isString())
        return img.toString();
    if (img.isArray() && !img.toArray().isEmpty())
        return img.toArray().at(0).toString();
    if (img.isObject())
        return img.toObject().value(QStringLiteral("name")).toString();
    return {};
}

} // namespace

QString artworkFilter(const AssetJob &job)
{
    return QStringLiteral("subject_key = ") + ArtworkEnsure::quoteFilter(job.subjectKey)
        + QStringLiteral(" && role = ")
        + ArtworkEnsure::quoteFilter(QStringLiteral("postcard"));
}

QString artworkSubjectKey(const AssetJob &job)
{
    if (!job.occasionId.isEmpty() || !job.label.isEmpty() || !job.start.isEmpty())
        return ArtworkEnsure::occasionSubjectKey(job.dayId, job.start, job.label);
    return ArtworkEnsure::daySubjectKey(job.country, job.portName);
}

QString artworkProject(const QJsonObject &row)
{
    return imageName(row);
}

QString captionFilter(const AssetJob &job)
{
    return QStringLiteral("subject_key = ") + ArtworkEnsure::quoteFilter(job.subjectKey)
        + QStringLiteral(" && role = ") + ArtworkEnsure::quoteFilter(QStringLiteral("hero"));
}

QString captionSubjectKey(const AssetJob &job)
{
    return QStringLiteral("days:") + job.date.toString(QStringLiteral("yyyy-MM-dd"));
}

QString captionProject(const QJsonObject &row)
{
    return row.value(QStringLiteral("text")).toString().trimmed();
}

/// Brief 09's last-good hero caption, one record per subject key.
///
/// TDD step 3.5. This pair used to be the third hand-rolled store on the
/// device, and the only one still opening its destination with
/// QIODevice::Truncate - a process killed mid-write left a truncated file and
/// every remembered caption went with it, which is precisely the defect Brief
/// 13 finding F2 took out of the other two. It is on the shared store now, so
/// the write is tmp-then-rename and a commit that cannot land leaves the
/// previous answer exactly where it was.
QString captionCacheLoad(const QString &root, const QString &key)
{
    if (root.isEmpty() || key.isEmpty())
        return {};
    DeviceStore store(root);
    const kvp::Result<QJsonObject> row =
        store.records().get(DeviceSchema::captionLastGood(), key);
    if (!row.ok())
        return {};
    return row.value().value(QStringLiteral("text")).toString().trimmed();
}

void captionCacheStore(const QString &root, const QString &key, const QString &value)
{
    if (root.isEmpty() || key.isEmpty() || value.isEmpty())
        return;
    QJsonObject record;
    record.insert(QStringLiteral("key"), key);
    record.insert(QStringLiteral("text"), value);
    DeviceStore store(root);
    // The result is deliberately dropped: a cache that cannot be written is a
    // caption that will be fetched again, and every caller here is on the paint
    // path. What must not happen is losing the caption that is already there,
    // and that is the store's guarantee, not this function's.
    store.records().upsert(DeviceSchema::captionLastGood(), record);
}

const AssetDescriptor kArtworkDescriptor{
    QLatin1StringView("artwork"),
    QLatin1StringView("artworks"),
    false,
    true,
    artworkFilter,
    artworkSubjectKey,
    artworkProject,
    {nullptr, nullptr},
    5000,
};

const AssetDescriptor kCaptionDescriptor{
    QLatin1StringView("caption"),
    QLatin1StringView("captions"),
    false,
    false,
    captionFilter,
    captionSubjectKey,
    captionProject,
    {captionCacheLoad, captionCacheStore},
    5000,
};
