#include "store/CaptureSchema.h"

using kvp::store::CollectionSchema;
using kvp::store::FieldKind;
using kvp::store::FieldSpec;

namespace CaptureSchema {

namespace {

FieldSpec text(const char *name, bool required = true)
{
    return FieldSpec{QString::fromLatin1(name), FieldKind::String, required};
}

FieldSpec whole(const char *name, bool required = true)
{
    return FieldSpec{QString::fromLatin1(name), FieldKind::Int, required};
}

FieldSpec number(const char *name, bool required = true)
{
    return FieldSpec{QString::fromLatin1(name), FieldKind::Double, required};
}

FieldSpec flag(const char *name, bool required = true)
{
    return FieldSpec{QString::fromLatin1(name), FieldKind::Bool, required};
}

FieldSpec object(const char *name, bool required = false)
{
    return FieldSpec{QString::fromLatin1(name), FieldKind::Object, required};
}

/// `entries[]`. Required means the ledger writes the key unconditionally, which
/// is a real contract: a row missing one of these came from something other
/// than `recordToJson`, and reading it as a partial row is how a ledger loses a
/// field quietly. The three optional ones are optional in the writer -
/// `coords` is written as JSON null when there is no fix, and
/// `ship_offset_min` and `screen` are written only when they have a value.
CollectionSchema mediaSchema()
{
    CollectionSchema schema;
    schema.name = media();
    schema.keyField = QStringLiteral("id");
    schema.fields = {
        text("id"),
        text("kind"),
        text("source"),
        text("import_filename"),
        text("import_captured_at"),
        text("import_device"),
        text("path"),
        text("poster"),
        whole("duration_ms"),
        text("sha256"),
        whole("bytes"),
        text("mime"),
        text("wall_at"),
        text("ship_at"),
        text("port_at"),
        text("day_date"),
        text("day_id"),
        text("occasion_id"),
        object("coords"),
        number("fix_accuracy_m"),
        text("place_name"),
        whole("ship_offset_min", false),
        number("clock_confidence"),
        text("offset_source"),
        text("device_local_id"),
        text("scope_kind"),
        text("scope_id"),
        text("caption"),
        text("transcript"),
        flag("screened"),
        text("screen_state"),
        object("screen"),
        text("import_route"),
        text("review_state"),
        text("trash_after"),
        text("backup"),
        text("remote_id"),
        flag("pixels_upright"),
        flag("hold_baked"),
        whole("hold_degrees"),
    };
    return schema;
}

/// `clocks[]`. Two shapes share one array and one collection (Brief 15 K39):
/// an anchor names boot_id and mono_ms, an observation names entry_id and
/// confidence, and neither carries the other's keys. So `id` is the only field
/// that can be required - marking any other one required would refuse half the
/// rows the ledger legitimately writes.
CollectionSchema clocksSchema()
{
    CollectionSchema schema;
    schema.name = clocks();
    schema.keyField = QStringLiteral("id");
    schema.fields = {
        text("id"),
        text("row_kind", false),
        text("entry_id", false),
        text("device_local_id", false),
        text("segment_id", false),
        text("day_date", false),
        whole("detected_offset_min", false),
        number("confidence", false),
        text("source", false),
        text("observed_at", false),
        text("boot_id", false),
        whole("mono_ms", false),
        whole("wall_ms", false),
        whole("trusted_ms", false),
        text("trusted_source", false),
        whole("uncertainty_ms", false),
        whole("tz_offset_min", false),
        whole("ship_offset_min", false),
    };
    return schema;
}

} // namespace

QString media()
{
    return QStringLiteral("capture_media");
}

QString clocks()
{
    return QStringLiteral("capture_clocks");
}

QStringList Provider::collections() const
{
    return {media(), clocks()};
}

std::optional<CollectionSchema> Provider::schemaFor(const QString &collection) const
{
    if (collection == media())
        return mediaSchema();
    if (collection == clocks())
        return clocksSchema();
    return std::nullopt;
}

} // namespace CaptureSchema
