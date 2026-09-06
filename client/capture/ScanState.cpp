#include "capture/ScanState.h"

#include "JsonFileStore.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

ScanState::ScanState(const QString &root)
    : m_root(root)
{
}

QString ScanState::path() const
{
    return QDir(m_root).filePath(QStringLiteral("scan_state.json"));
}

bool ScanState::load()
{
    m_loaded = true;
    if (m_root.isEmpty())
        return false;
    QJsonObject body;
    if (!JsonFileStore::read(path(), &body))
        return false;
    m_accessLevel = body.value(QStringLiteral("access_level")).toString(m_accessLevel);
    m_promptRefusedAt = body.value(QStringLiteral("prompt_refused_at")).toString();
    m_watermarkKind = body.value(QStringLiteral("watermark_kind")).toString(m_watermarkKind);
    m_mediaStoreVersion = body.value(QStringLiteral("media_store_version")).toString();
    m_generationAdded = qint64(body.value(QStringLiteral("generation_added")).toDouble());
    m_generationSeen = qint64(body.value(QStringLiteral("generation_seen")).toDouble());
    m_dateAddedMark = qint64(body.value(QStringLiteral("date_added_mark")).toDouble());
    m_windowsFolders.clear();
    const QJsonArray folders = body.value(QStringLiteral("windows_folders")).toArray();
    for (const QJsonValue &v : folders) {
        const QJsonObject o = v.toObject();
        WindowsFolderState folder;
        folder.root = o.value(QStringLiteral("root")).toString();
        const QJsonObject seen = o.value(QStringLiteral("seen")).toObject();
        for (auto it = seen.begin(); it != seen.end(); ++it) {
            const QJsonObject row = it.value().toObject();
            WindowsFileIdentity id;
            id.bytes = qint64(row.value(QStringLiteral("bytes")).toDouble());
            id.mtimeMs = qint64(row.value(QStringLiteral("mtime")).toDouble());
            id.sha256 = row.value(QStringLiteral("sha256")).toString();
            folder.seen.insert(it.key(), id);
        }
        m_windowsFolders.append(folder);
    }
    return true;
}

bool ScanState::save() const
{
    if (m_root.isEmpty())
        return false;
    QJsonObject body;
    body.insert(QStringLiteral("version"), 1);
    body.insert(QStringLiteral("access_level"), m_accessLevel);
    body.insert(QStringLiteral("prompt_refused_at"), m_promptRefusedAt);
    body.insert(QStringLiteral("watermark_kind"), m_watermarkKind);
    body.insert(QStringLiteral("media_store_version"), m_mediaStoreVersion);
    body.insert(QStringLiteral("generation_added"), double(m_generationAdded));
    body.insert(QStringLiteral("generation_seen"), double(m_generationSeen));
    body.insert(QStringLiteral("date_added_mark"), double(m_dateAddedMark));
    QJsonArray folders;
    for (const WindowsFolderState &folder : m_windowsFolders) {
        QJsonObject o;
        o.insert(QStringLiteral("root"), folder.root);
        QJsonObject seen;
        for (auto it = folder.seen.begin(); it != folder.seen.end(); ++it) {
            QJsonObject row;
            row.insert(QStringLiteral("bytes"), double(it.value().bytes));
            row.insert(QStringLiteral("mtime"), double(it.value().mtimeMs));
            row.insert(QStringLiteral("sha256"), it.value().sha256);
            seen.insert(it.key(), row);
        }
        o.insert(QStringLiteral("seen"), seen);
        folders.append(o);
    }
    body.insert(QStringLiteral("windows_folders"), folders);
    return JsonFileStore::write(path(), body);
}

QString ScanState::accessLevel() const
{
    return m_accessLevel;
}

void ScanState::setAccessLevel(const QString &level)
{
    m_accessLevel = level;
}

QString ScanState::promptRefusedAt() const
{
    return m_promptRefusedAt;
}

void ScanState::setPromptRefusedAt(const QString &iso)
{
    m_promptRefusedAt = iso;
}

bool ScanState::hasRefusedPrompt() const
{
    return !m_promptRefusedAt.isEmpty();
}

QString ScanState::watermarkKind() const
{
    return m_watermarkKind;
}

void ScanState::setWatermarkKind(const QString &kind)
{
    m_watermarkKind = kind;
}

QString ScanState::mediaStoreVersion() const
{
    return m_mediaStoreVersion;
}

void ScanState::setMediaStoreVersion(const QString &version)
{
    m_mediaStoreVersion = version;
}

qint64 ScanState::generationAdded() const
{
    return m_generationAdded;
}

void ScanState::setGenerationAdded(qint64 mark)
{
    m_generationAdded = mark;
}

qint64 ScanState::generationSeen() const
{
    return m_generationSeen;
}

void ScanState::setGenerationSeen(qint64 mark)
{
    m_generationSeen = mark;
}

qint64 ScanState::dateAddedMark() const
{
    return m_dateAddedMark;
}

void ScanState::setDateAddedMark(qint64 mark)
{
    m_dateAddedMark = mark;
}

QVector<WindowsFolderState> ScanState::windowsFolders() const
{
    return m_windowsFolders;
}

void ScanState::setWindowsFolders(const QVector<WindowsFolderState> &folders)
{
    m_windowsFolders = folders;
}

bool ScanState::windowsIsNew(const QString &root, const QString &rel, qint64 bytes,
                            qint64 mtimeMs, const QString &sha) const
{
    for (const WindowsFolderState &folder : m_windowsFolders) {
        if (folder.root != root)
            continue;
        const auto it = folder.seen.constFind(rel);
        if (it == folder.seen.cend())
            return true;
        // Identity is path + size + sha. mtime is recorded, not a newness key.
        // Enumerate may omit sha (hollow metadata). Then size+path decide.
        if (sha.isEmpty())
            return it->bytes != bytes;
        return it->bytes != bytes || it->sha256 != sha;
    }
    return true;
}

void ScanState::markWindowsSeen(const QString &root, const QString &rel, qint64 bytes,
                               qint64 mtimeMs, const QString &sha)
{
    for (WindowsFolderState &folder : m_windowsFolders) {
        if (folder.root != root)
            continue;
        WindowsFileIdentity id;
        id.bytes = bytes;
        id.mtimeMs = mtimeMs;
        id.sha256 = sha;
        folder.seen.insert(rel, id);
        return;
    }
    WindowsFolderState folder;
    folder.root = root;
    WindowsFileIdentity id;
    id.bytes = bytes;
    id.mtimeMs = mtimeMs;
    id.sha256 = sha;
    folder.seen.insert(rel, id);
    m_windowsFolders.append(folder);
}
