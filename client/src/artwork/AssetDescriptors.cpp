#include "AssetDescriptors.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringList>

namespace {

void parsePortTitle(const QString &title, QString *placeName, QString *country)
{
    const int comma = title.lastIndexOf(QLatin1Char(','));
    if (comma < 0) {
        *placeName = title.trimmed();
        country->clear();
    } else {
        *placeName = title.left(comma).trimmed();
        *country = title.mid(comma + 1).trimmed();
    }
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

QVector<AssetRow> projectArtwork(const QJsonArray &items)
{
    QVector<AssetRow> rows;
    rows.reserve(items.size());
    for (const QJsonValue &value : items) {
        const QJsonObject obj = value.toObject();
        AssetRow row;
        row.id = obj.value(QStringLiteral("id")).toString();
        row.status = obj.value(QStringLiteral("status")).toString();
        row.subjectKey = obj.value(QStringLiteral("subject_key")).toString();
        row.payload = imageName(obj);
        row.imageSha256 = obj.value(QStringLiteral("image_sha256")).toString();
        row.width = obj.value(QStringLiteral("width")).toInt();
        row.height = obj.value(QStringLiteral("height")).toInt();
        row.hasPayload = !row.payload.isEmpty();
        rows.append(row);
    }
    return rows;
}

QVector<AssetRow> projectCaption(const QJsonArray &items)
{
    QVector<AssetRow> rows;
    rows.reserve(items.size());
    for (const QJsonValue &value : items) {
        const QJsonObject obj = value.toObject();
        AssetRow row;
        row.id = obj.value(QStringLiteral("id")).toString();
        row.status = obj.value(QStringLiteral("status")).toString();
        row.subjectKey = obj.value(QStringLiteral("subject_key")).toString();
        row.payload = obj.value(QStringLiteral("text")).toString().trimmed();
        row.hasPayload = !row.payload.isEmpty();
        rows.append(row);
    }
    return rows;
}

QString artworkFilter(const SubjectRef &subject)
{
    const QString role = subject.role.isEmpty() ? QStringLiteral("postcard") : subject.role;
    const QString key = subject.subjectKey.trimmed();
    const QString id = subject.subjectId.trimmed();
    if (!key.isEmpty() && !id.isEmpty()) {
        return QStringLiteral("(subject_key = ") + AssetKeys::quoteFilter(key)
            + QStringLiteral(" || subject_id = ") + AssetKeys::quoteFilter(id)
            + QStringLiteral(") && role = ") + AssetKeys::quoteFilter(role);
    }
    if (!key.isEmpty()) {
        return QStringLiteral("subject_key = ") + AssetKeys::quoteFilter(key)
            + QStringLiteral(" && role = ") + AssetKeys::quoteFilter(role);
    }
    return QStringLiteral("subject_id = ") + AssetKeys::quoteFilter(id)
        + QStringLiteral(" && role = ") + AssetKeys::quoteFilter(role);
}

QString captionFilter(const SubjectRef &subject)
{
    const QString role = subject.role.isEmpty() ? QStringLiteral("hero") : subject.role;
    return QStringLiteral("subject_key = ") + AssetKeys::quoteFilter(subject.subjectKey)
        + QStringLiteral(" && role = ") + AssetKeys::quoteFilter(role);
}

QString artworkLookup(const AssetJob &job)
{
    QString placeName;
    QString country;
    parsePortTitle(job.portTitle, &placeName, &country);
    QString filter = QStringLiteral("country = ") + AssetKeys::quoteFilter(country)
        + QStringLiteral(" && place_name = ") + AssetKeys::quoteFilter(placeName);
    if (job.date.isValid()) {
        filter += QStringLiteral(" && date ~ ")
            + AssetKeys::quoteFilter(job.date.toString(QStringLiteral("yyyy-MM-dd")));
    }
    return filter;
}

QString captionLookup(const AssetJob &job)
{
    if (!job.date.isValid())
        return {};
    return QStringLiteral("date ~ ")
        + AssetKeys::quoteFilter(job.date.toString(QStringLiteral("yyyy-MM-dd")));
}

QString artworkSubjectKey(const AssetJob &job)
{
    if (!job.subjectKey.isEmpty())
        return job.subjectKey;
    if (job.kind == AssetJob::Kind::Occasion
        || job.collection == QLatin1String("occasions")) {
        if (job.dayId.isEmpty() && job.start.isEmpty() && job.label.isEmpty())
            return {};
        return AssetKeys::occasionSubjectKey(job.dayId, job.start, job.label);
    }
    QString placeName;
    QString country;
    parsePortTitle(job.portTitle, &placeName, &country);
    return AssetKeys::daySubjectKey(country, placeName);
}

QString captionSubjectKeyFn(const AssetJob &job)
{
    if (!job.subjectKey.isEmpty())
        return job.subjectKey;
    return AssetKeys::captionSubjectKey(job.date);
}

} // namespace

QString AssetKeys::slugPart(const QString &value)
{
    const QString lowered = value.toLower().normalized(QString::NormalizationForm_D);
    QString out;
    bool dash = false;
    for (const QChar ch : lowered) {
        const QChar::Category cat = ch.category();
        if (cat == QChar::Mark_NonSpacing || cat == QChar::Mark_SpacingCombining
            || cat == QChar::Mark_Enclosing) {
            continue;
        }
        const ushort u = ch.unicode();
        const bool alnum = (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9');
        if (alnum) {
            out += ch;
            dash = false;
        } else if (!out.isEmpty() && !dash) {
            out += QLatin1Char('-');
            dash = true;
        }
    }
    if (out.endsWith(QLatin1Char('-')))
        out.chop(1);
    return out;
}

QString AssetKeys::quoteFilter(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QString AssetKeys::daySubjectKey(const QString &country, const QString &placeName)
{
    return QStringLiteral("days:") + slugPart(country) + QLatin1Char('/')
        + slugPart(placeName);
}

QString AssetKeys::getUniqueID(const QString &occasionId)
{
    return slugPart(occasionId);
}

QString AssetKeys::occasionSubjectKey(const QString &uniqueId)
{
    return QStringLiteral("occasions:") + getUniqueID(uniqueId);
}

QString AssetKeys::occasionSubjectKey(const QString &dayId, const QString &start,
                                      const QString &label)
{
    return QStringLiteral("occasions:") + slugPart(dayId) + QLatin1Char('/')
        + slugPart(start) + QLatin1Char('/') + slugPart(label);
}

QString AssetKeys::startFromTime(const QString &time)
{
    const QString trimmed = time.trimmed();
    if (trimmed.isEmpty())
        return {};
    QString clock;
    QString mer;
    const int sp = trimmed.indexOf(QLatin1Char(' '));
    if (sp < 0) {
        clock = trimmed;
    } else {
        clock = trimmed.left(sp);
        mer = trimmed.mid(sp + 1).trimmed().toUpper();
    }
    const QStringList parts = clock.split(QLatin1Char(':'));
    if (parts.size() < 2)
        return {};
    bool okH = false;
    bool okM = false;
    int h = parts.at(0).toInt(&okH);
    int m = parts.at(1).toInt(&okM);
    if (!okH || !okM)
        return {};
    if (mer == QLatin1String("PM") && h < 12)
        h += 12;
    if (mer == QLatin1String("AM") && h == 12)
        h = 0;
    return QStringLiteral("%1:%2")
        .arg(h, 2, 10, QLatin1Char('0'))
        .arg(m, 2, 10, QLatin1Char('0'));
}

QString AssetKeys::captionSubjectKey(const QDate &date)
{
    return QStringLiteral("days:") + date.toString(Qt::ISODate);
}

AssetJob AssetJobs::postcardHero(const QDate &date, const QString &portTitle)
{
    AssetJob job;
    job.kind = AssetJob::Kind::Ensure;
    job.primary = true;
    job.allowPoll = true;
    job.date = date;
    job.portTitle = portTitle;
    job.collection = QStringLiteral("days");
    job.role = QStringLiteral("postcard");
    return job;
}

AssetJob AssetJobs::postcardPrefetch(const QDate &date, const QString &portTitle)
{
    AssetJob job;
    job.kind = AssetJob::Kind::Prefetch;
    job.primary = false;
    job.allowPoll = false;
    job.date = date;
    job.portTitle = portTitle;
    job.collection = QStringLiteral("days");
    job.role = QStringLiteral("postcard");
    return job;
}

AssetJob AssetJobs::occasion(const QString &occasionId, const QString &dayId,
                             const QString &start, const QString &label,
                             const QString &scope)
{
    AssetJob job;
    job.kind = AssetJob::Kind::Occasion;
    job.primary = false;
    job.allowPoll = true;
    job.occasionId = occasionId;
    job.dayId = dayId;
    job.start = start;
    job.label = label;
    job.scope = scope;
    job.collection = QStringLiteral("occasions");
    job.role = QStringLiteral("postcard");
    return job;
}

AssetJob AssetJobs::captionHero(const QDate &date)
{
    AssetJob job;
    job.kind = AssetJob::Kind::Ensure;
    job.primary = true;
    job.allowPoll = true;
    job.date = date;
    job.collection = QStringLiteral("days");
    job.role = QStringLiteral("hero");
    return job;
}

const AssetDescriptor &artworkDescriptor()
{
    static const AssetDescriptor d = [] {
        AssetDescriptor row;
        row.name = QLatin1StringView("artwork");
        row.collection = QLatin1StringView("artworks");
        row.readOnly = false;
        row.filter = artworkFilter;
        row.subjectKey = artworkSubjectKey;
        row.project = projectArtwork;
        row.lookup = artworkLookup;
        row.refreshMs = 5000;
        row.binaryPayload = true;
        row.emptyPayloadIsInFlight = true;
        row.listsOccasionChildren = true;
        row.defaultRole = QLatin1StringView("postcard");
        return row;
    }();
    return d;
}

const AssetDescriptor &captionDescriptor()
{
    static const AssetDescriptor d = [] {
        AssetDescriptor row;
        row.name = QLatin1StringView("caption");
        row.collection = QLatin1StringView("captions");
        row.readOnly = false;
        row.filter = captionFilter;
        row.subjectKey = captionSubjectKeyFn;
        row.project = projectCaption;
        row.lookup = captionLookup;
        row.refreshMs = 5000;
        row.binaryPayload = false;
        row.emptyPayloadIsInFlight = false;
        row.listsOccasionChildren = false;
        row.defaultRole = QLatin1StringView("hero");
        return row;
    }();
    return d;
}
