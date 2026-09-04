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

} // namespace

QString tripCalendar()
{
    return QStringLiteral("trip_calendar");
}

QString leaveByAnswers()
{
    return QStringLiteral("leave_by_answers");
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
    names.append(syncBookkeeping());
    return names;
}

std::optional<CollectionSchema> Provider::schemaFor(const QString &collection) const
{
    if (collection == tripCalendar())
        return tripCalendarSchema();
    if (collection == leaveByAnswers())
        return leaveByAnswersSchema();
    for (const CollectionSchema &schema : kvp::sync::OfflineQueue::schemas()) {
        if (schema.name == collection)
            return schema;
    }
    return m_capture.schemaFor(collection);
}

} // namespace DeviceSchema
