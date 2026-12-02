#include "TripDataParser.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

#include <optional>

namespace {

QString str(const QJsonObject &o, const char *key, const QString &fallback)
{
    return o.value(QLatin1String(key)).toString(fallback);
}

// A present but unreadable number keeps the fallback, same as an unreadable date.
int integer(const QJsonObject &o, const char *key, int fallback)
{
    const QJsonValue value = o.value(QLatin1String(key));
    if (!value.isDouble())
        return fallback;
    return value.toInt();
}

// Absent or unreadable is absent, and never a number. integer() above cannot
// answer this question: it conflates "the key was missing" with "the key held
// its fallback", and 0 is a legal ship-time offset that must read as
// present-and-zero. Two functions because there are two questions, not because
// one was copied.
std::optional<int> optionalInteger(const QJsonObject &o, const char *key)
{
    const QJsonValue value = o.value(QLatin1String(key));
    if (!value.isDouble())
        return std::nullopt;
    return value.toInt();
}

double real(const QJsonObject &o, const char *key, double fallback)
{
    const QJsonValue value = o.value(QLatin1String(key));
    if (!value.isDouble())
        return fallback;
    return value.toDouble();
}

QString field(const QJsonObject &row, const char *key)
{
    return row.value(QLatin1String(key)).toString();
}

bool flag(const QJsonObject &row, const char *key)
{
    return row.value(QLatin1String(key)).toBool();
}

// A missing or non-array value is unreadable. Keep the fallback list.
bool readableArray(const QJsonObject &o, const char *key, QJsonArray *out)
{
    const QJsonValue value = o.value(QLatin1String(key));
    if (!value.isArray())
        return false;
    *out = value.toArray();
    return true;
}

} // namespace

QPair<QString, QString> splitOnce(const QString &input, QChar sep)
{
    const qsizetype at = input.indexOf(sep);
    if (at < 0)
        return {input, QString()};
    return {input.left(at), input.mid(at + 1)};
}

QString clockOf(const QString &time)
{
    return splitOnce(time, QLatin1Char(' ')).first;
}

QString meridiemOf(const QString &time)
{
    return splitOnce(time, QLatin1Char(' ')).second.toLower();
}

TripHeader parseTripHeader(const QJsonObject &object, const TripHeader &fallback)
{
    TripHeader header = fallback;
    header.label = str(object, "label", fallback.label);
    header.shipShortName = str(object, "shipShortName", fallback.shipShortName);
    header.dayCount = integer(object, "dayCount", fallback.dayCount);

    const QDate liveDate = QDate::fromString(str(object, "liveDate", QString()), Qt::ISODate);
    if (liveDate.isValid())
        header.liveDate = liveDate;
    return header;
}

void readScalarFields(TripData &data, const QJsonObject &object, const TripData &fallback)
{
    data.label = str(object, "label", fallback.label);
    data.shipShortName = str(object, "shipShortName", fallback.shipShortName);
    data.dayCount = integer(object, "dayCount", fallback.dayCount);
    data.ashoreRange = str(object, "ashoreRange", fallback.ashoreRange);
    data.gangwayOpen = str(object, "gangwayOpen", fallback.gangwayOpen);
    data.allAboardHhmm = str(object, "allAboardHhmm", fallback.allAboardHhmm);
    // Absent or unreadable keeps the fallback, the same contract every other key
    // in this function has. What differs is that "absent" is representable here.
    if (const std::optional<int> offset = optionalInteger(object, "segmentTimeOffsetMin"))
        data.segmentTimeOffsetMin = offset;
    data.postcardNote = str(object, "postcardNote", fallback.postcardNote);
    data.dayNumber = integer(object, "dayNumber", fallback.dayNumber);
    data.artworkKey = str(object, "artworkKey", fallback.artworkKey);
    data.dayKind = str(object, "dayKind", fallback.dayKind);
    data.portTitle = str(object, "portTitle", fallback.portTitle);
    data.leaveBy = str(object, "leaveBy", fallback.leaveBy);
    data.travelMeta = str(object, "travelMeta", fallback.travelMeta);
    data.locationTitle = str(object, "locationTitle", fallback.locationTitle);
    data.locationMeta = str(object, "locationMeta", fallback.locationMeta);
    data.slackLine = str(object, "slackLine", fallback.slackLine);
    data.slackMinutes = integer(object, "slackMinutes", fallback.slackMinutes);
    data.allAboard = str(object, "allAboard", fallback.allAboard);
    data.shipTimeLabel = str(object, "shipTimeLabel", fallback.shipTimeLabel);
    data.clockLabel = str(object, "clockLabel", fallback.clockLabel);
    data.positionLabel = str(object, "positionLabel", fallback.positionLabel);
    data.groupTitle = str(object, "groupTitle", fallback.groupTitle);
    data.journeyProgress = real(object, "journeyProgress", fallback.journeyProgress);

    // A present but unreadable date keeps the previous date. QLocale must never
    // format an invalid QDate, because that prints an empty banner.
    const QDate date = QDate::fromString(str(object, "date", QString()), Qt::ISODate);
    if (date.isValid())
        data.date = date;
}

void readOccasions(TripData &data, const QJsonObject &object)
{
    QJsonArray occasions;
    if (readableArray(object, "occasions", &occasions)) {
        data.occasions.clear();
        for (const QJsonValue &row : occasions) {
            if (!row.isObject())
                continue;
            const QJsonObject objectRow = row.toObject();
            const QString time = field(objectRow, "time");
            Occasion occasion;
            occasion.time = time;
            occasion.clock = clockOf(time);
            occasion.meridiem = meridiemOf(time);
            occasion.name = field(objectRow, "name");
            occasion.note = field(objectRow, "note");
            occasion.eyebrow = field(objectRow, "eyebrow");
            occasion.detail = field(objectRow, "detail");
            occasion.critical = flag(objectRow, "critical");
            occasion.artworkKey = field(objectRow, "artworkKey");
            occasion.dayId = field(objectRow, "dayId");
            occasion.start = field(objectRow, "start");
            occasion.id = field(objectRow, "id");
            data.occasions.push_back(occasion);
        }
    }
}

void readGroupRows(TripData &data, const QJsonObject &object)
{
    QJsonArray group;
    if (readableArray(object, "groupRows", &group)) {
        data.groupRows.clear();
        for (const QJsonValue &row : group) {
            if (!row.isObject())
                continue;
            const QJsonObject objectRow = row.toObject();
            data.groupRows.push_back(GroupRow{field(objectRow, "dot"), field(objectRow, "line")});
        }
    }
}

TripData parseTripData(const QJsonObject &object, const TripData &fallback)
{
    TripData data = fallback;
    readScalarFields(data, object, fallback);
    readOccasions(data, object);
    readGroupRows(data, object);
    return data;
}

bool parseDays(const QJsonObject &object, QVector<TripData> *out)
{
    QJsonArray days;
    if (!readableArray(object, "days", &days))
        return false;
    out->clear();
    for (const QJsonValue &row : days) {
        if (!row.isObject())
            continue;
        out->push_back(parseTripData(row.toObject(), TripData{}));
    }
    return true;
}
