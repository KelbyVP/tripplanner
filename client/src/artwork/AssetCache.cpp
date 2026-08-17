#include "AssetCache.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace {

QString entryKey(const QString &key, const QString &role)
{
    return key + QLatin1Char('|') + role;
}

QString extensionFor(const QByteArray &bytes)
{
    static const char kPngSig[] = "\x89PNG\r\n\x1a\n";
    if (bytes.startsWith(QByteArray::fromRawData(kPngSig, 8)))
        return QStringLiteral(".png");
    return QStringLiteral(".webp");
}

QString fileNameFor(const QString &key, const QString &sha256, const QByteArray &bytes)
{
    QString slug = key.section(QLatin1Char(':'), -1);
    slug.replace(QLatin1Char('/'), QLatin1Char('-'));
    return slug + QLatin1Char('.') + sha256.left(8) + extensionFor(bytes);
}

bool magicMatchesName(const QByteArray &head, const QString &name)
{
    const QString ext = QFileInfo(name).suffix().toLower();
    static const char kPngSig[] = "\x89PNG\r\n\x1a\n";
    const bool isPng = head.startsWith(QByteArray::fromRawData(kPngSig, 8));
    if (ext == QLatin1String("png"))
        return isPng;
    if (ext == QLatin1String("webp"))
        return !isPng;
    return true;
}

QString manifestPath(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("manifest.json"));
}

QJsonObject loadEntries(const QString &root)
{
    QFile f(manifestPath(root));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return {};
    return doc.object().value(QStringLiteral("entries")).toObject();
}

bool saveEntries(const QString &root, const QJsonObject &entries)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("entries"), entries);
    QFile f(manifestPath(root));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray json = QJsonDocument(obj).toJson(QJsonDocument::Indented);
    const bool ok = f.write(json) == json.size();
    f.close();
    return ok;
}

QString pendingPath(const QString &root)
{
    return QDir(root).filePath(QStringLiteral("pending.json"));
}

} // namespace

AssetCache::AssetCache(const QString &root)
    : m_root(QDir::cleanPath(QFileInfo(root).absoluteFilePath()))
{
}

QString AssetCache::write(const QString &key, const QString &role,
                          const QByteArray &bytes, const QString &sha256,
                          const QString &artworkId, int w, int h)
{
    if (bytes.isEmpty())
        return {};

    if (!QDir(m_root).exists() && !QDir().mkpath(m_root))
        return {};

    const QString name = fileNameFor(key, sha256, bytes);
    const QString path = QDir(m_root).filePath(name);
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return {};
    out.write(bytes);
    out.close();

    QJsonObject entries = loadEntries(m_root);
    const QString mk = entryKey(key, role);
    const QString oldName = entries.value(mk).toObject()
                                .value(QStringLiteral("file")).toString();
    if (!oldName.isEmpty() && oldName != name)
        QFile::remove(QDir(m_root).filePath(oldName));

    QJsonObject entry;
    entry.insert(QStringLiteral("file"), name);
    entry.insert(QStringLiteral("w"), w);
    entry.insert(QStringLiteral("h"), h);
    entry.insert(QStringLiteral("sha256"), sha256);
    entry.insert(QStringLiteral("artwork_id"), artworkId);
    entries.insert(mk, entry);

    if (!saveEntries(m_root, entries)) {
        QFile::remove(path);
        return {};
    }
    return QFileInfo(path).absoluteFilePath();
}

bool AssetCache::writeText(const QString &key, const QString &role, const QString &text)
{
    if (key.isEmpty() || text.trimmed().isEmpty())
        return false;
    if (!QDir(m_root).exists() && !QDir().mkpath(m_root))
        return false;

    QJsonObject entries = loadEntries(m_root);
    QJsonObject entry = entries.value(entryKey(key, role)).toObject();
    entry.insert(QStringLiteral("text"), text);
    entries.insert(entryKey(key, role), entry);
    return saveEntries(m_root, entries);
}

QString AssetCache::pathIfFresh(const QString &key, const QString &role,
                                const QString &expectedSha256)
{
    if (expectedSha256.isEmpty())
        return {};

    QJsonObject entries = loadEntries(m_root);
    const QString mk = entryKey(key, role);
    if (!entries.contains(mk))
        return {};

    const QJsonObject entry = entries.value(mk).toObject();
    const QString stored = entry.value(QStringLiteral("sha256")).toString();
    const QString name = entry.value(QStringLiteral("file")).toString();
    const QString path = QDir(m_root).filePath(name);
    QByteArray head;
    {
        QFile onDisk(path);
        if (onDisk.open(QIODevice::ReadOnly))
            head = onDisk.read(16);
    }
    if (stored != expectedSha256 || name.isEmpty() || !QFileInfo(path).isFile()
        || !magicMatchesName(head, name)) {
        if (!name.isEmpty())
            QFile::remove(path);
        entries.remove(mk);
        saveEntries(m_root, entries);
        return {};
    }
    return QFileInfo(path).absoluteFilePath();
}

QString AssetCache::fileUrl(const QString &path)
{
    const QFileInfo info(path);
    if (!info.isFile())
        return {};
    return QUrl::fromLocalFile(info.absoluteFilePath()).toString();
}

QString AssetCache::pathIfPresent(const QString &key, const QString &role)
{
    QJsonObject entries = loadEntries(m_root);
    const QJsonObject entry = entries.value(entryKey(key, role)).toObject();
    const QString sha = entry.value(QStringLiteral("sha256")).toString();
    return pathIfFresh(key, role, sha);
}

QString AssetCache::textIfPresent(const QString &key, const QString &role) const
{
    const QJsonObject entry = loadEntries(m_root).value(entryKey(key, role)).toObject();
    return entry.value(QStringLiteral("text")).toString().trimmed();
}

void AssetCache::enqueuePending(const QJsonObject &request)
{
    const QString key = request.value(QStringLiteral("subject_key")).toString();
    if (key.isEmpty())
        return;
    if (!QDir(m_root).exists() && !QDir().mkpath(m_root))
        return;
    QJsonArray list = pendingRequests();
    for (const QJsonValue &value : list) {
        if (value.toObject().value(QStringLiteral("subject_key")).toString() == key)
            return;
    }
    list.append(request);
    savePending(list);
}

QJsonArray AssetCache::pendingRequests() const
{
    QFile f(pendingPath(m_root));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return {};
    return doc.object().value(QStringLiteral("requests")).toArray();
}

void AssetCache::savePending(const QJsonArray &requests)
{
    if (!QDir(m_root).exists() && !QDir().mkpath(m_root))
        return;
    QJsonObject obj;
    obj.insert(QStringLiteral("requests"), requests);
    QFile f(pendingPath(m_root));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
}
