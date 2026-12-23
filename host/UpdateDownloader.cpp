#include "UpdateDownloader.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>

bool UpdateDownloader::verifyFileSha256(const QString &filePath, const QString &expectedSha256)
{
    const QString expected = expectedSha256.trimmed().toLower();
    if (expected.isEmpty())
        return false;
    QFile checkFile(filePath);
    if (!checkFile.open(QIODevice::ReadOnly))
        return false;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&checkFile))
        return false;
    const QString actualHash = QString::fromLatin1(hash.result().toHex()).toLower();
    return actualHash == expected;
}

void UpdateDownloader::save(IHttpGet &http, const UpdateArtifact &artifact, const QString &targetPath,
                            const Progress &progress, const Finished &finished)
{
    if (!artifact.url.isValid()) {
        if (finished)
            finished({}, QStringLiteral("Invalid download URL"));
        return;
    }

    const QString expectedSha = artifact.sha256.trimmed().toLower();
    const qint64 expectedSize = artifact.size;
    if (expectedSha.isEmpty()) {
        if (finished)
            finished({}, QStringLiteral("Missing SHA-256 checksum in update manifest"));
        return;
    }

    QDir().mkpath(QFileInfo(targetPath).dir().absolutePath());
    const QString partPath = targetPath + QStringLiteral(".part");
    QFile::remove(partPath);

    auto *file = new QFile(partPath);
    if (!file->open(QIODevice::WriteOnly)) {
        delete file;
        if (finished)
            finished({}, QStringLiteral("Cannot write to target file"));
        return;
    }

    http.download(artifact.url, file, progress,
                  [file, targetPath, partPath, expectedSha, expectedSize, finished](const QByteArray &, const QString &error) {
                      const bool flushed = file->flush();
                      const bool fileErr = (file->error() != QFileDevice::NoError);
                      file->close();
                      delete file;

                      if (!error.isEmpty()) {
                          QFile::remove(partPath);
                          if (finished)
                              finished({}, error);
                          return;
                      }
                      if (!flushed || fileErr) {
                          QFile::remove(partPath);
                          if (finished)
                              finished({}, QStringLiteral("Disk write failed while saving file"));
                          return;
                      }

                      if (expectedSize > 0 && QFileInfo(partPath).size() != expectedSize) {
                          QFile::remove(partPath);
                          if (finished)
                              finished({}, QStringLiteral("Downloaded file is shorter than the manifest size"));
                          return;
                      }

                      if (!verifyFileSha256(partPath, expectedSha)) {
                          QFile::remove(partPath);
                          if (finished)
                              finished({}, QStringLiteral("SHA-256 checksum mismatch"));
                          return;
                      }

                      QFile::remove(targetPath);
                      if (!QFile::rename(partPath, targetPath)) {
                          QFile::remove(partPath);
                          if (finished)
                              finished({}, QStringLiteral("Failed to rename downloaded file"));
                          return;
                      }
                      if (finished)
                          finished(targetPath, {});
                  });
}
