#include "MemoriesDescriptor.h"

#include "ArtworkEnsure.h"

#include <QJsonArray>
#include <QJsonValue>
#include <QUrlQuery>

namespace {

const QLatin1StringView kServiceEmail("artwork-client@tripplanner.local");

QUrl memoriesListUrl(const QUrl &base, int page, int perPage)
{
    QUrl url(base);
    url.setPath(QStringLiteral("/api/collections/memories/records"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("page"), QString::number(page));
    query.addQueryItem(QStringLiteral("perPage"), QString::number(perPage));
    url.setQuery(query);
    return url;
}

QUrl memoriesFileUrl(const QUrl &base, const QString &id, const QString &file)
{
    QUrl url(base);
    url.setPath(QStringLiteral("/api/files/memories/") + id + QLatin1Char('/') + file);
    return url;
}

QUrl memoriesTokenUrl(const QUrl &base)
{
    QUrl url(base);
    url.setPath(QStringLiteral("/api/files/token"));
    return url;
}

bool memoriesEmailAllowed(const QString &email)
{
    const QString trimmed = email.trimmed();
    if (trimmed.isEmpty())
        return false;
    return trimmed.compare(kServiceEmail, Qt::CaseInsensitive) != 0;
}

QString memoriesMediaName(const QJsonObject &row)
{
    const QJsonValue media = row.value(QStringLiteral("media"));
    if (media.isString())
        return media.toString();
    if (media.isObject())
        return media.toObject().value(QStringLiteral("name")).toString();
    if (media.isArray() && !media.toArray().isEmpty()) {
        const QJsonValue first = media.toArray().at(0);
        if (first.isString())
            return first.toString();
        if (first.isObject())
            return first.toObject().value(QStringLiteral("name")).toString();
    }
    return {};
}

QString dayDateOf(const QJsonObject &row)
{
    const QJsonValue day = row.value(QStringLiteral("day"));
    if (day.isString()) {
        const QString text = day.toString();
        if (text.size() >= 10 && text.at(4) == QLatin1Char('-'))
            return text.left(10);
        return {};
    }
    if (day.isObject())
        return day.toObject().value(QStringLiteral("date")).toString();
    const QJsonObject expand = row.value(QStringLiteral("expand")).toObject();
    return expand.value(QStringLiteral("day")).toObject().value(QStringLiteral("date")).toString();
}

CaptureRecord memoriesToRecord(const QJsonObject &row)
{
    CaptureRecord rec;
    rec.remoteId = row.value(QStringLiteral("id")).toString();
    rec.createdBy = row.value(QStringLiteral("created_by")).toString();
    rec.kind = row.value(QStringLiteral("kind")).toString();
    rec.caption = row.value(QStringLiteral("caption")).toString();
    rec.shipAt = row.value(QStringLiteral("segment_time")).toString();
    rec.dayDate = dayDateOf(row);
    rec.source = QStringLiteral("app_capture");
    rec.screened = false;
    rec.screenState.clear();
    rec.backup = QStringLiteral("local_only");
    rec.scopeKind = QStringLiteral("personal");
    return rec;
}

} // namespace

const AssetDescriptor kMemoriesDescriptor{
    QLatin1StringView("memories"),
    QLatin1StringView("memories"),
    true,
    true,
    nullptr,
    nullptr,
    nullptr,
    {nullptr, nullptr},
    0,
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
     nullptr, nullptr, nullptr},
    {},
    {
        memoriesListUrl,
        memoriesFileUrl,
        memoriesTokenUrl,
        memoriesEmailAllowed,
        memoriesMediaName,
        memoriesToRecord,
    },
};
