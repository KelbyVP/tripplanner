#include "ScanState.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

ScanState ScanState::load(const QString &path)
{
    ScanState s;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return s;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    s.accessLevel = o.value(QStringLiteral("access_level")).toString();
    s.promptRefusedAt = o.value(QStringLiteral("prompt_refused_at")).toString();
    s.watermarkKind = o.value(QStringLiteral("watermark_kind")).toString();
    if (s.watermarkKind.isEmpty())
        s.watermarkKind = QStringLiteral("generation");
    s.mediaStoreVersion = o.value(QStringLiteral("media_store_version")).toString();
    s.generationAdded = qint64(o.value(QStringLiteral("generation_added")).toDouble());
    s.dateAddedMark = qint64(o.value(QStringLiteral("date_added_mark")).toDouble());
    const QJsonArray folders = o.value(QStringLiteral("windows_folders")).toArray();
    for (const QJsonValue &v : folders) {
        const QJsonObject fo = v.toObject();
        const QString root = fo.value(QStringLiteral("root")).toString();
        if (root.isEmpty())
            continue;
        s.windowsFolders.append(root);
        const QJsonObject seen = fo.value(QStringLiteral("seen")).toObject();
        for (auto it = seen.begin(); it != seen.end(); ++it) {
            const QJsonObject e = it.value().toObject();
            FolderSeenEntry ent;
            ent.bytes = qint64(e.value(QStringLiteral("bytes")).toDouble());
            ent.mtime = qint64(e.value(QStringLiteral("mtime")).toDouble());
            ent.sha256 = e.value(QStringLiteral("sha256")).toString();
            s.seen[root].insert(it.key(), ent);
        }
    }
    return s;
}

bool ScanState::save(const QString &path) const
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QJsonObject o;
    o.insert(QStringLiteral("version"), 1);
    o.insert(QStringLiteral("access_level"), accessLevel);
    o.insert(QStringLiteral("prompt_refused_at"), promptRefusedAt);
    o.insert(QStringLiteral("watermark_kind"), watermarkKind);
    o.insert(QStringLiteral("media_store_version"), mediaStoreVersion);
    o.insert(QStringLiteral("generation_added"), double(generationAdded));
    o.insert(QStringLiteral("date_added_mark"), double(dateAddedMark));
    QJsonArray folders;
    QStringList roots = windowsFolders;
    for (auto it = seen.begin(); it != seen.end(); ++it) {
        if (!roots.contains(it.key()))
            roots.append(it.key());
    }
    for (const QString &root : roots) {
        QJsonObject fo;
        fo.insert(QStringLiteral("root"), root);
        QJsonObject seenObj;
        const auto entries = seen.value(root);
        for (auto it = entries.begin(); it != entries.end(); ++it) {
            QJsonObject e;
            e.insert(QStringLiteral("bytes"), double(it.value().bytes));
            e.insert(QStringLiteral("mtime"), double(it.value().mtime));
            e.insert(QStringLiteral("sha256"), it.value().sha256);
            seenObj.insert(it.key(), e);
        }
        fo.insert(QStringLiteral("seen"), seenObj);
        folders.append(fo);
    }
    o.insert(QStringLiteral("windows_folders"), folders);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(QJsonDocument(o).toJson(QJsonDocument::Compact)) > 0;
}

bool ScanState::identitySeen(const QString &root, const QString &rel, qint64 bytes,
                             const QString &sha256) const
{
    const auto folder = seen.constFind(root);
    if (folder == seen.constEnd())
        return false;
    const auto ent = folder->constFind(rel);
    if (ent == folder->constEnd())
        return false;
    return ent->bytes == bytes && ent->sha256.compare(sha256, Qt::CaseInsensitive) == 0;
}

void ScanState::rememberIdentity(const QString &root, const QString &rel, qint64 bytes,
                                 qint64 mtime, const QString &sha256)
{
    FolderSeenEntry e;
    e.bytes = bytes;
    e.mtime = mtime;
    e.sha256 = sha256;
    seen[root].insert(rel, e);
    if (!windowsFolders.contains(root))
        windowsFolders.append(root);
}
