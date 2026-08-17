#include "DayIdentityDescriptor.h"

#include "AssetDescriptor.h"

namespace {

QUrlQuery dayIdentityFilter(const SubjectRef &subject)
{
    return dayIdentityDaysQuery(subject.id, 1);
}

QString dayIdentityKey(const SubjectRef &subject)
{
    if (!subject.key.isEmpty())
        return subject.key;
    return QStringLiteral("calendar");
}

AssetProjection dayIdentityProject(const QJsonArray &)
{
    return {};
}

} // namespace

AssetDescriptor dayIdentityDescriptor()
{
    AssetDescriptor d;
    d.name = QLatin1String("day-identity");
    d.collection = QLatin1String("days");
    d.readOnly = true;
    d.filter = &dayIdentityFilter;
    d.subjectKey = &dayIdentityKey;
    d.project = &dayIdentityProject;
    d.refreshMs = 0;
    d.binaryPayload = false;
    return d;
}

QUrlQuery dayIdentityTripListQuery()
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("sort"), QStringLiteral("+start"));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    return query;
}

QUrlQuery dayIdentityDaysQuery(const QString &tripId, int page)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("trip=") + AssetKeys::quoteFilter(tripId));
    query.addQueryItem(QStringLiteral("sort"), QStringLiteral("+date"));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    query.addQueryItem(QStringLiteral("page"),
                       QString::number(page < 1 ? 1 : page));
    return query;
}

QJsonObject pickDayIdentityTrip(const QJsonArray &items, const QString &reservation)
{
    const QString wanted = reservation.trimmed();
    if (!wanted.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            if (row.value(QStringLiteral("reservation")).toString() == wanted)
                return row;
        }
        return {};
    }
    if (items.size() == 1)
        return items.at(0).toObject();
    return {};
}

QJsonObject dayIdentityTripFromReply(const QJsonObject &body)
{
    if (body.contains(QStringLiteral("items"))) {
        const QJsonArray items = body.value(QStringLiteral("items")).toArray();
        if (items.isEmpty())
            return {};
        return items.at(0).toObject();
    }
    return body;
}

bool dayIdentityTripOk(const QJsonObject &trip)
{
    return !trip.value(QStringLiteral("id")).toString().trimmed().isEmpty();
}

int dayIdentityTotalPages(const QJsonObject &body)
{
    const int pages = body.value(QStringLiteral("totalPages")).toInt();
    return pages < 1 ? 1 : pages;
}
