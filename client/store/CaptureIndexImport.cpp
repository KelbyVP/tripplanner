#include "store/CaptureIndexImport.h"

#include "store/CaptureSchema.h"

#include <kvp/core/atomicfile.h>
#include <kvp/store/schema.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVector>

using kvp::store::CollectionSchema;
using kvp::store::validateRecord;

namespace {

using Summary = kvp::Result<CaptureImportSummary>;

Summary parseFailure(const QString &message)
{
    return Summary::failure(kvp::ErrorCode::Parse, message);
}

/// One array of the ledger, checked against its schema.
///
/// Returns the rows to write, or the first reason they cannot be written. The
/// caller writes nothing until every array has answered.
bool collectRows(const QJsonObject &body, const QString &key, const CollectionSchema &schema,
                 QVector<QJsonObject> *out, QString *reason)
{
    if (!body.contains(key))
        return true;
    const QJsonValue value = body.value(key);
    if (!value.isArray()) {
        *reason = key + QStringLiteral(" is not an array");
        return false;
    }
    const QJsonArray rows = value.toArray();
    for (const QJsonValue &row : rows) {
        if (!row.isObject()) {
            *reason = key + QStringLiteral(" holds something that is not a row");
            return false;
        }
        const QJsonObject record = row.toObject();
        const QStringList wrong = validateRecord(schema, record);
        if (!wrong.isEmpty()) {
            *reason = wrong.join(QStringLiteral("; "));
            return false;
        }
        out->append(record);
    }
    return true;
}

/// Refuses an array this import does not own, by name.
///
/// Nothing writes a tombstone or a conflict today - both are read-through in
/// `FileCaptureIndex` - and step 5.3 owns them. Dropping them silently is how a
/// ledger loses a delete, so the day 5.3 writes one, this says so.
bool refuseUnowned(const QJsonObject &body, const QString &key, const QString &singular,
                   QString *reason)
{
    if (!body.contains(key))
        return true;
    const QJsonValue value = body.value(key);
    if (!value.isArray()) {
        *reason = key + QStringLiteral(" is not an array");
        return false;
    }
    if (!value.toArray().isEmpty()) {
        *reason = QStringLiteral("the ledger carries a %1 row, which step 5.3 owns; "
                                 "this import moves entries and clocks only")
                      .arg(singular);
        return false;
    }
    return true;
}

} // namespace

kvp::Result<CaptureImportSummary> importCaptureIndex(const QString &indexPath,
                                                     kvp::store::IRecordStore &store)
{
    QByteArray bytes;
    if (!kvp::ReadFileWithScratchFallback(indexPath, &bytes)) {
        return Summary::failure(kvp::ErrorCode::FileMissing,
                                QStringLiteral("no capture ledger at ") + indexPath);
    }

    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return parseFailure(indexPath + QStringLiteral(" is not a JSON object"));
    const QJsonObject body = doc.object();

    CaptureSchema::Provider schemas;
    const std::optional<CollectionSchema> mediaSchema =
        schemas.schemaFor(CaptureSchema::media());
    const std::optional<CollectionSchema> clockSchema =
        schemas.schemaFor(CaptureSchema::clocks());
    if (!mediaSchema.has_value() || !clockSchema.has_value())
        return parseFailure(QStringLiteral("the capture schema declares no ledger collection"));

    QString reason;
    if (!refuseUnowned(body, QStringLiteral("tombstones"), QStringLiteral("tombstone"), &reason))
        return parseFailure(reason);
    if (!refuseUnowned(body, QStringLiteral("conflicts"), QStringLiteral("conflict"), &reason))
        return parseFailure(reason);

    QVector<QJsonObject> media;
    QVector<QJsonObject> clocks;
    if (!collectRows(body, QStringLiteral("entries"), *mediaSchema, &media, &reason))
        return parseFailure(reason);
    if (!collectRows(body, QStringLiteral("clocks"), *clockSchema, &clocks, &reason))
        return parseFailure(reason);

    // Only now does anything land, and it lands as one batch. Everything above
    // is a decision about the whole file, so a REFUSED ledger leaves the store
    // byte for byte as it was - and `upsertAll` is what makes the WRITE half
    // say the same thing. A loop over `upsert` could not: a write that failed
    // on the fifth of ten rows left four behind, reported a failure, and left
    // a half import that reads as a success to whoever looks next.
    QVector<kvp::store::RecordWrite> writes;
    writes.reserve(media.size() + clocks.size());
    for (const QJsonObject &row : media)
        writes.append(kvp::store::RecordWrite{CaptureSchema::media(), row});
    for (const QJsonObject &row : clocks)
        writes.append(kvp::store::RecordWrite{CaptureSchema::clocks(), row});

    const kvp::Result<void> wrote = store.upsertAll(writes);
    if (!wrote.ok())
        return Summary::failure(wrote.error());

    CaptureImportSummary summary;
    summary.media = int(media.size());
    summary.clocks = int(clocks.size());
    return Summary::success(summary);
}
