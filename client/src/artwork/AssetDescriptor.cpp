#include "AssetDescriptor.h"

#include "ArtworkEnsure.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace {

QString quoteFilter(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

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
    return QStringLiteral("subject_key = ") + quoteFilter(job.subjectKey)
        + QStringLiteral(" && role = ") + quoteFilter(QStringLiteral("postcard"));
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
    return QStringLiteral("subject_key = ") + quoteFilter(job.subjectKey)
        + QStringLiteral(" && role = ") + quoteFilter(QStringLiteral("hero"));
}

QString captionSubjectKey(const AssetJob &job)
{
    return QStringLiteral("days:") + job.date.toString(QStringLiteral("yyyy-MM-dd"));
}

QString captionProject(const QJsonObject &row)
{
    return row.value(QStringLiteral("text")).toString().trimmed();
}

QString captionCacheLoad(const QString &root, const QString &key)
{
    if (root.isEmpty() || key.isEmpty())
        return {};
    QFile f(QDir(root).filePath(QStringLiteral("last-good.json")));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
    return obj.value(key).toString().trimmed();
}

void captionCacheStore(const QString &root, const QString &key, const QString &value)
{
    if (root.isEmpty() || key.isEmpty() || value.isEmpty())
        return;
    QDir().mkpath(root);
    QJsonObject obj;
    QFile f(QDir(root).filePath(QStringLiteral("last-good.json")));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isObject())
            obj = doc.object();
        f.close();
    }
    obj.insert(key, value);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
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
