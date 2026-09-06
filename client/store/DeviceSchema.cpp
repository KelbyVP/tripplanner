#include "store/DeviceSchema.h"

#include <kvp/sync/queue.h>

using kvp::store::CollectionSchema;
using kvp::store::FieldKind;
using kvp::store::FieldSpec;

namespace DeviceSchema {

namespace {

FieldSpec text(const char *name, bool required = true)
{
    return FieldSpec{QString::fromLatin1(name), FieldKind::String, required};
}

FieldSpec whole(const char *name, bool required = true)
{
    return FieldSpec{QString::fromLatin1(name), FieldKind::Int, required};
}

FieldSpec object(const char *name, bool required = true)
{
    return FieldSpec{QString::fromLatin1(name), FieldKind::Object, required};
}

FieldSpec array(const char *name, bool required = true)
{
    return FieldSpec{QString::fromLatin1(name), FieldKind::Array, required};
}

/// The last-good calendar. `trip` and `days` carry the server's own shapes, so
/// the day keys stay named and typed where they always were - in
/// `DayIdentityCache`'s day object and `DayIdentityProject`'s reader - and this
/// declaration does not become a second, half-copied spelling of them.
///
/// `live_date` is optional because a server that has not said which day is live
/// is a real state, and writing "" for it would make an unanswered calendar
/// indistinguishable from one whose live day is genuinely unknown.
CollectionSchema tripCalendarSchema()
{
    CollectionSchema schema;
    schema.name = tripCalendar();
    schema.keyField = QStringLiteral("id");
    schema.fields = {
        text("id"),
        object("trip"),
        text("live_date", false),
        array("days"),
        // K-12. The trip's legs, as server rows, so the per-day vehicle name is
        // re-derived on read by the one covering rule rather than trusted from
        // a stored answer. Optional because a file written before K-12 carries
        // no such key and must still be a hit: the calendar still paints, and
        // every day simply names no vehicle until the next refresh.
        array("segments", false),
    };
    return schema;
}

/// One remembered leave-by answer. `engine_version` is required and checked on
/// read: an answer produced by a formula this build no longer runs is a miss,
/// not a paint (Brief 13 K4).
CollectionSchema leaveByAnswersSchema()
{
    CollectionSchema schema;
    schema.name = leaveByAnswers();
    schema.keyField = QStringLiteral("date");
    schema.fields = {
        text("date"),
        whole("engine_version"),
        text("inputs_hash", false),
        object("snapshot"),
        object("inputs"),
    };
    return schema;
}

/// One remembered day of the diary. `mapper_version` is the writer's, not this
/// file's: `OccasionDescriptor` owns what the current version IS, and this only
/// says the record must carry one.
CollectionSchema occasionDaysSchema()
{
    CollectionSchema schema;
    schema.name = occasionDays();
    schema.keyField = QStringLiteral("date");
    schema.fields = {
        text("date"),
        text("day_id"),
        whole("mapper_version"),
        array("items"),
    };
    return schema;
}

/// The remembered caption for one subject key. `text` is required because an
/// empty last-good is not an answer: the caller never stores one, and a record
/// that carried one would paint a blank line where the old caption was.
CollectionSchema captionLastGoodSchema()
{
    CollectionSchema schema;
    schema.name = captionLastGood();
    schema.keyField = QStringLiteral("key");
    schema.fields = {
        text("key"),
        text("text"),
    };
    return schema;
}

/// The W4 reading. Every field required: a record missing its divergence, or
/// its instant, is not evidence, and `sleepEvidenceFromRecord` refuses it in
/// the same direction. Nothing here is optional because nothing here has a
/// meaningful absent state - an unread counter has no record at all.
CollectionSchema sleepEvidenceSchema()
{
    CollectionSchema schema;
    schema.name = sleepEvidence();
    schema.keyField = QStringLiteral("id");
    schema.fields = {
        text("id"),
        text("boot_id"),
        whole("sleep_counting_ms"),
        whole("working_only_ms"),
        whole("divergence_ms"),
        whole("recorded_at_ms"),
    };
    return schema;
}

} // namespace

QString tripCalendar()
{
    return QStringLiteral("trip_calendar");
}

QString leaveByAnswers()
{
    return QStringLiteral("leave_by_answers");
}

QString occasionDays()
{
    return QStringLiteral("occasion_days");
}

QString captionLastGood()
{
    return QStringLiteral("caption_last_good");
}

QString sleepEvidence()
{
    return QStringLiteral("sleep_evidence");
}

QStringList syncBookkeeping()
{
    QStringList names;
    for (const CollectionSchema &schema : kvp::sync::OfflineQueue::schemas())
        names.append(schema.name);
    return names;
}

QStringList Provider::collections() const
{
    QStringList names = m_capture.collections();
    names.append(tripCalendar());
    names.append(leaveByAnswers());
    names.append(occasionDays());
    names.append(captionLastGood());
    names.append(sleepEvidence());
    names.append(syncBookkeeping());
    return names;
}

std::optional<CollectionSchema> Provider::schemaFor(const QString &collection) const
{
    if (collection == tripCalendar())
        return tripCalendarSchema();
    if (collection == leaveByAnswers())
        return leaveByAnswersSchema();
    if (collection == occasionDays())
        return occasionDaysSchema();
    if (collection == captionLastGood())
        return captionLastGoodSchema();
    if (collection == sleepEvidence())
        return sleepEvidenceSchema();
    for (const CollectionSchema &schema : kvp::sync::OfflineQueue::schemas()) {
        if (schema.name == collection)
            return schema;
    }
    return m_capture.schemaFor(collection);
}

} // namespace DeviceSchema
