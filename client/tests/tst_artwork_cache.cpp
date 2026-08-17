// Seam 5: AssetCache. Temp root. No QStandardPaths. No socket.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUrl>

#include "AssetCache.h"

namespace {

const QString kKey = QStringLiteral("days:canada/halifax");
const QString kRole = QStringLiteral("postcard");
const QString kManifestKey = QStringLiteral("days:canada/halifax|postcard");
const QString kSha = QStringLiteral(
    "7f3a91c2aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
const QString kShaOther = QStringLiteral(
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");
const QString kArtworkId = QStringLiteral("art_halifax_1");
const QByteArray kBytes = QByteArrayLiteral("RIFF....WEBP-postcard");

QJsonObject readManifest(const QString &root)
{
    QFile f(QDir(root).filePath(QStringLiteral("manifest.json")));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

QJsonObject readEntry(const QString &root, const QString &entryKey = kManifestKey)
{
    return readManifest(root).value(QStringLiteral("entries")).toObject()
        .value(entryKey).toObject();
}

} // namespace

class TstAssetCache : public QObject
{
    Q_OBJECT

private slots:
    void writeCreatesFileManifestAndFileUrl();
    void freshHashNeedsNoRewrite();
    void hashMismatchIsAMiss();
    void zeroBytesRejectedWithNoEntry();
    void missingParentDirIsCreated();
    void pathIfFreshMissesWhenEmpty();
    void fileUrlRequiresARealLocalFile();
    void rewriteSameKeyNewHashReplacesFile();
    void missingFileOnDiskIsAMiss();
    void emptyExpectedShaIsAMiss();
    void corruptManifestDoesNotKeepAStaleEntry();
    void writeFailsWhenRootIsAFile();
    void writeFailsWhenManifestPathIsADirectory();
    void writeFailsWhenDestPathIsADirectory();
    void writePngBytesUsesPngExtension();
    void pathIfFreshRejectsWebpNameWithPngMagic();
    void pathIfFreshAcceptsUnknownExtension();
    void pathIfPresentReadsStoredSha();
    void pathIfPresentMissesWhenEmpty();
    void pendingEnqueueDedupesBySubjectKey();
    void pendingEmptyWhenMissingFile();
    void pendingCorruptJsonIsEmpty();
    void savePendingWhenPathIsADirectory();
    void pendingEnqueueCreatesMissingRoot();
    void pendingFailsWhenRootCannotBeCreated();
    void writeTextRoundTrip();
    void writeTextRejectsEmpty();
    void writeTextFailsWhenRootIsAFile();
};

void TstAssetCache::writeCreatesFileManifestAndFileUrl()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());

    const QString path = cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720);
    QVERIFY(!path.isEmpty());
    QVERIFY(QFile::exists(path));
    QCOMPARE(QFileInfo(path).fileName(),
             QStringLiteral("canada-halifax.7f3a91c2.webp"));
    QFile body(path);
    QVERIFY(body.open(QIODevice::ReadOnly));
    QCOMPARE(body.readAll(), kBytes);

    const QJsonObject entry = readEntry(tmp.path());
    QCOMPARE(entry.value(QStringLiteral("file")).toString(),
             QStringLiteral("canada-halifax.7f3a91c2.webp"));
    QCOMPARE(entry.value(QStringLiteral("w")).toInt(), 1080);
    QCOMPARE(entry.value(QStringLiteral("h")).toInt(), 720);
    QCOMPARE(entry.value(QStringLiteral("sha256")).toString(), kSha);
    QCOMPARE(entry.value(QStringLiteral("artwork_id")).toString(), kArtworkId);

    const QString url = AssetCache::fileUrl(path);
    QVERIFY(url.startsWith(QStringLiteral("file://")));
    const QString local = QUrl(url).toLocalFile();
    QVERIFY(QFileInfo::exists(local));
    QVERIFY(QFileInfo(local).isFile());
    QCOMPARE(QFileInfo(local).absoluteFilePath(),
             QFileInfo(path).absoluteFilePath());
}

void TstAssetCache::freshHashNeedsNoRewrite()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());

    const QString written = cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720);
    QVERIFY(!written.isEmpty());
    const QDateTime before = QFileInfo(written).lastModified();

    const QString fresh = cache.pathIfFresh(kKey, kRole, kSha);
    QCOMPARE(fresh, written);
    QVERIFY(QFile::exists(fresh));
    QCOMPARE(QFileInfo(written).lastModified(), before);
    QCOMPARE(QFileInfo(written).size(), kBytes.size());
}

void TstAssetCache::hashMismatchIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());

    const QString written = cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720);
    QVERIFY(QFile::exists(written));

    const QString miss = cache.pathIfFresh(kKey, kRole, kShaOther);
    QVERIFY(miss.isEmpty());
    QVERIFY(!QFile::exists(written));
    QVERIFY(readEntry(tmp.path()).isEmpty());
}

void TstAssetCache::zeroBytesRejectedWithNoEntry()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());

    const QString path = cache.write(kKey, kRole, QByteArray(), kSha, kArtworkId, 1080, 720);
    QVERIFY(path.isEmpty());
    QVERIFY(!QFile::exists(
        QDir(tmp.path()).filePath(QStringLiteral("canada-halifax.7f3a91c2.webp"))));
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(QStringLiteral("manifest.json"))));
    QVERIFY(cache.pathIfFresh(kKey, kRole, kSha).isEmpty());
}

void TstAssetCache::missingParentDirIsCreated()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString root = QDir(tmp.path()).filePath(QStringLiteral("nested/artwork"));
    QVERIFY(!QFileInfo::exists(root));

    AssetCache cache(root);
    const QString path = cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720);
    QVERIFY(!path.isEmpty());
    QVERIFY(QFileInfo(root).isDir());
    QVERIFY(QFile::exists(path));
    QVERIFY(path.startsWith(QDir::cleanPath(root)));
}

void TstAssetCache::pathIfFreshMissesWhenEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    QVERIFY(cache.pathIfFresh(kKey, kRole, kSha).isEmpty());
}

void TstAssetCache::fileUrlRequiresARealLocalFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(AssetCache::fileUrl(QString()).isEmpty());
    QVERIFY(AssetCache::fileUrl(
                QDir(tmp.path()).filePath(QStringLiteral("missing.webp"))).isEmpty());
    QVERIFY(AssetCache::fileUrl(tmp.path()).isEmpty());
}

void TstAssetCache::rewriteSameKeyNewHashReplacesFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());

    const QString first = cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720);
    QVERIFY(QFile::exists(first));

    const QByteArray nextBytes = QByteArrayLiteral("RIFF....WEBP-v2");
    const QString nextId = QStringLiteral("art_halifax_2");
    const QString second = cache.write(kKey, kRole, nextBytes, kShaOther, nextId, 800, 600);
    QVERIFY(!second.isEmpty());
    QVERIFY(QFile::exists(second));
    QVERIFY(!QFile::exists(first));
    QCOMPARE(QFileInfo(second).fileName(),
             QStringLiteral("canada-halifax.bbbbbbbb.webp"));

    const QJsonObject entry = readEntry(tmp.path());
    QCOMPARE(entry.value(QStringLiteral("sha256")).toString(), kShaOther);
    QCOMPARE(entry.value(QStringLiteral("artwork_id")).toString(), nextId);
    QCOMPARE(entry.value(QStringLiteral("w")).toInt(), 800);
    QCOMPARE(entry.value(QStringLiteral("h")).toInt(), 600);

    QCOMPARE(cache.pathIfFresh(kKey, kRole, kShaOther), second);
}

void TstAssetCache::missingFileOnDiskIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    const QString written = cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720);
    QVERIFY(QFile::remove(written));
    QVERIFY(cache.pathIfFresh(kKey, kRole, kSha).isEmpty());
    QVERIFY(readEntry(tmp.path()).isEmpty());
}

void TstAssetCache::emptyExpectedShaIsAMiss()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    const QString written = cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720);
    QVERIFY(cache.pathIfFresh(kKey, kRole, QString()).isEmpty());
    QVERIFY(QFile::exists(written));
    QCOMPARE(readEntry(tmp.path()).value(QStringLiteral("sha256")).toString(), kSha);
}

void TstAssetCache::corruptManifestDoesNotKeepAStaleEntry()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QFile bad(QDir(tmp.path()).filePath(QStringLiteral("manifest.json")));
    QVERIFY(bad.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(bad.write(QByteArrayLiteral("not-json")) > 0);
    bad.close();

    AssetCache cache(tmp.path());
    QVERIFY(cache.pathIfFresh(kKey, kRole, kSha).isEmpty());

    const QString path = cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720);
    QVERIFY(!path.isEmpty());
    QCOMPARE(readEntry(tmp.path()).value(QStringLiteral("sha256")).toString(), kSha);
}

void TstAssetCache::writeFailsWhenRootIsAFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("blocker"));
    QFile f(blocker);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QVERIFY(f.write(QByteArrayLiteral("x")) == 1);
    f.close();

    AssetCache cache(QDir(blocker).filePath(QStringLiteral("artwork")));
    QVERIFY(cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720).isEmpty());
}

void TstAssetCache::writeFailsWhenManifestPathIsADirectory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(QDir(tmp.path()).mkdir(QStringLiteral("manifest.json")));

    AssetCache cache(tmp.path());
    QVERIFY(cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720).isEmpty());
    QVERIFY(!QFileInfo(
                QDir(tmp.path()).filePath(QStringLiteral("canada-halifax.7f3a91c2.webp")))
                 .isFile());
}

void TstAssetCache::writeFailsWhenDestPathIsADirectory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(QDir(tmp.path()).mkdir(QStringLiteral("canada-halifax.7f3a91c2.webp")));

    AssetCache cache(tmp.path());
    QVERIFY(cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720).isEmpty());
}

void TstAssetCache::writePngBytesUsesPngExtension()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    const QByteArray png = QByteArray::fromHex(
        "89504e470d0a1a0a0000000d4948445200000001000000010802000000907753de");
    const QString path = cache.write(kKey, kRole, png, kSha, kArtworkId, 1080, 720);
    QVERIFY(!path.isEmpty());
    QCOMPARE(QFileInfo(path).suffix(), QStringLiteral("png"));
    QCOMPARE(QFileInfo(path).fileName(),
             QStringLiteral("canada-halifax.7f3a91c2.png"));
    QCOMPARE(readEntry(tmp.path()).value(QStringLiteral("file")).toString(),
             QStringLiteral("canada-halifax.7f3a91c2.png"));
    QCOMPARE(cache.pathIfFresh(kKey, kRole, kSha), path);
}

void TstAssetCache::pathIfFreshRejectsWebpNameWithPngMagic()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QByteArray png = QByteArray::fromHex(
        "89504e470d0a1a0a0000000d4948445200000001000000010802000000907753de");
    const QString staleName = QStringLiteral("canada-halifax.7f3a91c2.webp");
    QFile stale(QDir(tmp.path()).filePath(staleName));
    QVERIFY(stale.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(stale.write(png) == png.size());
    stale.close();

    QJsonObject entry;
    entry.insert(QStringLiteral("file"), staleName);
    entry.insert(QStringLiteral("sha256"), kSha);
    entry.insert(QStringLiteral("w"), 1080);
    entry.insert(QStringLiteral("h"), 720);
    entry.insert(QStringLiteral("artwork_id"), kArtworkId);
    QJsonObject entries;
    entries.insert(kManifestKey, entry);
    QJsonObject root;
    root.insert(QStringLiteral("entries"), entries);
    QFile manifest(QDir(tmp.path()).filePath(QStringLiteral("manifest.json")));
    QVERIFY(manifest.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(manifest.write(QJsonDocument(root).toJson()) > 0);
    manifest.close();

    AssetCache cache(tmp.path());
    QVERIFY(cache.pathIfFresh(kKey, kRole, kSha).isEmpty());
    QVERIFY(!QFile::exists(QDir(tmp.path()).filePath(staleName)));
}

void TstAssetCache::pathIfFreshAcceptsUnknownExtension()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString staleName = QStringLiteral("canada-halifax.7f3a91c2.bin");
    QFile stale(QDir(tmp.path()).filePath(staleName));
    QVERIFY(stale.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(stale.write(kBytes) == kBytes.size());
    stale.close();

    QJsonObject entry;
    entry.insert(QStringLiteral("file"), staleName);
    entry.insert(QStringLiteral("sha256"), kSha);
    entry.insert(QStringLiteral("w"), 1080);
    entry.insert(QStringLiteral("h"), 720);
    entry.insert(QStringLiteral("artwork_id"), kArtworkId);
    QJsonObject entries;
    entries.insert(kManifestKey, entry);
    QJsonObject root;
    root.insert(QStringLiteral("entries"), entries);
    QFile manifest(QDir(tmp.path()).filePath(QStringLiteral("manifest.json")));
    QVERIFY(manifest.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(manifest.write(QJsonDocument(root).toJson()) > 0);
    manifest.close();

    AssetCache cache(tmp.path());
    const QString fresh = cache.pathIfFresh(kKey, kRole, kSha);
    QVERIFY(!fresh.isEmpty());
    QCOMPARE(QFileInfo(fresh).fileName(), staleName);
}

void TstAssetCache::pathIfPresentReadsStoredSha()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    const QString path = cache.write(kKey, kRole, kBytes, kSha, kArtworkId, 1080, 720);
    QVERIFY(!path.isEmpty());
    QCOMPARE(cache.pathIfPresent(kKey, kRole), path);
}

void TstAssetCache::pathIfPresentMissesWhenEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    QVERIFY(cache.pathIfPresent(kKey, kRole).isEmpty());
}

void TstAssetCache::pendingEnqueueDedupesBySubjectKey()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    QJsonObject first;
    first.insert(QStringLiteral("subject_key"), QStringLiteral("occasions:day4/08-00/breakfast"));
    first.insert(QStringLiteral("subject_id"), QStringLiteral("occ1"));
    cache.enqueuePending(first);
    cache.enqueuePending(first);
    QJsonObject second;
    second.insert(QStringLiteral("subject_key"), QStringLiteral("occasions:day5/08-00/breakfast"));
    second.insert(QStringLiteral("subject_id"), QStringLiteral("occ2"));
    cache.enqueuePending(second);
    QCOMPARE(cache.pendingRequests().size(), 2);
    QJsonArray kept;
    kept.append(second);
    cache.savePending(kept);
    QCOMPARE(cache.pendingRequests().size(), 1);
    QCOMPARE(cache.pendingRequests().at(0).toObject().value(QStringLiteral("subject_id")).toString(),
             QStringLiteral("occ2"));
    QJsonObject emptyKey;
    emptyKey.insert(QStringLiteral("subject_id"), QStringLiteral("x"));
    cache.enqueuePending(emptyKey);
    QCOMPARE(cache.pendingRequests().size(), 1);
}

void TstAssetCache::pendingEmptyWhenMissingFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    QVERIFY(cache.pendingRequests().isEmpty());
}

void TstAssetCache::pendingCorruptJsonIsEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QFile f(QDir(tmp.path()).filePath(QStringLiteral("pending.json")));
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(f.write(QByteArrayLiteral("[]")) > 0);
    f.close();
    AssetCache cache(tmp.path());
    QVERIFY(cache.pendingRequests().isEmpty());
}

void TstAssetCache::savePendingWhenPathIsADirectory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QVERIFY(QDir(tmp.path()).mkdir(QStringLiteral("pending.json")));
    AssetCache cache(tmp.path());
    QJsonArray list;
    QJsonObject row;
    row.insert(QStringLiteral("subject_key"), QStringLiteral("occasions:x"));
    list.append(row);
    cache.savePending(list);
    QVERIFY(cache.pendingRequests().isEmpty());
}

void TstAssetCache::pendingEnqueueCreatesMissingRoot()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString nested = QDir(tmp.path()).filePath(QStringLiteral("nested-cache"));
    AssetCache cache(nested);
    QJsonObject row;
    row.insert(QStringLiteral("subject_key"), QStringLiteral("occasions:day4/08-00/breakfast"));
    cache.enqueuePending(row);
    QCOMPARE(cache.pendingRequests().size(), 1);
    QVERIFY(QDir(nested).exists());
}

void TstAssetCache::pendingFailsWhenRootCannotBeCreated()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("blocker"));
    QFile f(blocker);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QVERIFY(f.write(QByteArrayLiteral("x")) == 1);
    f.close();

    AssetCache cache(QDir(blocker).filePath(QStringLiteral("artwork")));
    QJsonObject row;
    row.insert(QStringLiteral("subject_key"), QStringLiteral("occasions:x"));
    cache.enqueuePending(row);
    QVERIFY(cache.pendingRequests().isEmpty());
    QJsonArray list;
    list.append(row);
    cache.savePending(list);
    QVERIFY(cache.pendingRequests().isEmpty());
}

void TstAssetCache::writeTextRoundTrip()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    QVERIFY(cache.writeText(kKey, QStringLiteral("hero"),
                            QStringLiteral("We sat on the rail.")));
    QCOMPARE(cache.textIfPresent(kKey, QStringLiteral("hero")),
             QStringLiteral("We sat on the rail."));
    QVERIFY(cache.textIfPresent(kKey, kRole).isEmpty());
}

void TstAssetCache::writeTextRejectsEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    QVERIFY(!cache.writeText(kKey, QStringLiteral("hero"), QString()));
    QVERIFY(cache.textIfPresent(kKey, QStringLiteral("hero")).isEmpty());
}

void TstAssetCache::writeTextFailsWhenRootIsAFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString blocker = QDir(tmp.path()).filePath(QStringLiteral("blocker"));
    QFile f(blocker);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QVERIFY(f.write(QByteArrayLiteral("x")) == 1);
    f.close();

    AssetCache cache(QDir(blocker).filePath(QStringLiteral("artwork")));
    QVERIFY(!cache.writeText(kKey, QStringLiteral("hero"),
                             QStringLiteral("We sat on the rail.")));
}

QTEST_MAIN(TstAssetCache)
#include "tst_artwork_cache.moc"
