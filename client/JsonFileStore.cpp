#include "JsonFileStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>

namespace {

/// Reads one file, or misses. Split out so the destination and the scratch file
/// are parsed by the same body rather than by two.
bool readObject(const QString &path, QJsonObject *out)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject())
        return false;
    *out = doc.object();
    return true;
}

/// Moves a completed scratch file onto its destination. QFile::rename refuses an
/// existing destination, so the old file goes first. A move that still cannot
/// land takes the scratch file with it, so a caller never inherits a stray file
/// under a name it did not ask for.
bool commit(const QString &scratch, const QString &path)
{
    QFile::remove(path);
    if (QFile::rename(scratch, path))
        return true;
    QFile::remove(scratch);
    return false;
}

} // namespace

QString JsonFileStore::tempPathFor(const QString &path)
{
    return path + QStringLiteral(".tmp");
}

bool JsonFileStore::writeBytes(const QString &path, const QByteArray &bytes)
{
    if (bytes.isEmpty())
        return false;

    const QString parent = QFileInfo(path).absolutePath();
    if (!QDir(parent).exists() && !QDir().mkpath(parent))
        return false;

    const QString scratch = tempPathFor(path);
    // A scratch file left by a killed run is stale by definition and must not
    // make this write fail. A directory standing on that name cannot be removed
    // here, and the open below then fails, which is the intended answer.
    QFile::remove(scratch);

    QFile out(scratch);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const bool written = out.write(bytes) == bytes.size();
    out.close();
    if (!written) {
        QFile::remove(scratch);
        return false;
    }
    // The whole point of the two steps: nothing touches the name a reader looks
    // under until the bytes are complete somewhere else. A short write returns
    // here, with the destination still holding the last good answer.
    return commit(scratch, path);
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
    if (readObject(path, &parsed)) {
        *out = parsed;
        return true;
    }
    // The one instant a rename cannot cover on its own is between removing the
    // old destination and moving the new file onto its name: a process killed
    // there has a complete scratch file and no destination at all. Recovering
    // it is the difference between last-good surviving and last-good blanking.
    // Only when nothing occupies the destination - something unreadable sitting
    // on that name is a miss, not a licence to serve a stale scratch file.
    if (QFileInfo::exists(path) || !readObject(tempPathFor(path), &parsed))
        return false;
    *out = parsed;
    return true;
}
