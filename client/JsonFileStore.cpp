#include "JsonFileStore.h"

#include <kvp/core/atomicfile.h>

#include <QJsonDocument>

/// The tmp-then-rename body moved to kvp-shared/core-kernel in TDD 01 Phase 5
/// step 5.1, because `store`'s FileRecordStore needed the same write and a
/// second copy of a shape this project has already been bitten by is not a
/// shape to copy. What stays here is the JSON half - serialize, parse, and the
/// rule that something unreadable on the destination is a miss - because that
/// is TripPlanner's, not the shared library's.
namespace {

/// Parses one file, or misses. Split out so the destination and the scratch
/// file are read by the same body rather than by two.
bool readObject(const QString &path, QJsonObject *out)
{
    QByteArray bytes;
    if (!kvp::ReadFileWithScratchFallback(path, &bytes))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    if (!doc.isObject())
        return false;
    *out = doc.object();
    return true;
}

} // namespace

QString JsonFileStore::tempPathFor(const QString &path)
{
    return kvp::AtomicScratchPath(path);
}

bool JsonFileStore::writeBytes(const QString &path, const QByteArray &bytes)
{
    return kvp::WriteFileAtomic(path, bytes);
}

bool JsonFileStore::write(const QString &path, const QJsonObject &body)
{
    return writeBytes(path, QJsonDocument(body).toJson(QJsonDocument::Indented));
}

bool JsonFileStore::read(const QString &path, QJsonObject *out)
{
    if (!out)
        return false;
    QJsonObject parsed;
    if (!readObject(path, &parsed))
        return false;
    *out = parsed;
    return true;
}
