#pragma once

#include <QByteArray>
#include <QJsonDocument>
#include <QString>

/// One read of a curated pack. `error` empty means `document` is a JSON object.
/// A miss, unreadable file, invalid JSON, or a non-object document sets `error`
/// and leaves `document` null. Callers do not invent a pack on that path.
struct PackRead {
    QJsonDocument document;
    QString error;

    bool ok() const { return error.isEmpty(); }
};

/// Generalized from InTownPack, LeaveByWalkPack, and SyncedCollections.
/// `parse` reads bytes, `load` reads a filesystem path, `shipped` reads a Qt
/// resource path. All three return the same `PackRead`.
namespace PackReader {

PackRead parse(const QByteArray &bytes);
PackRead load(const QString &path);
PackRead shipped(const QString &resourcePath);

} // namespace PackReader
