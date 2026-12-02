#include "UpdateDownloader.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>

void UpdateDownloader::save(IHttpGet &http, const UpdateArtifact &artifact, const QString &targetPath,
                            const Progress &progress, const Finished &finished)
{
    if (!artifact.url.isValid()) {
        if (finished)
            finished({}, QStringLiteral("Invalid download URL"));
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
                  [file, targetPath, partPath, artifact, finished](const QByteArray &, const QString &error) {
                      file->flush();
                      file->close();
                      delete file;

                      if (!error.isEmpty()) {
                          QFile::remove(partPath);
                          if (finished)
                              finished({}, error);
                          return;
                      }

                      if (!artifact.sha256.isEmpty()) {
                          QFile checkFile(partPath);
                          if (checkFile.open(QIODevice::ReadOnly)) {
                              QCryptographicHash hash(QCryptographicHash::Sha256);
                              if (hash.addData(&checkFile)) {
                                  const QString actualHash =
                                      QString::fromLatin1(hash.result().toHex()).toLower();
                                  if (actualHash != artifact.sha256) {
                                      checkFile.close();
                                      QFile::remove(partPath);
                                      if (finished)
                                          finished({}, QStringLiteral("SHA-256 checksum mismatch"));
                                      return;
                                  }
                              }
                          }
                      }

                      QFile::remove(targetPath);
                      if (!QFile::rename(partPath, targetPath)) {
                          if (finished)
                              finished({}, QStringLiteral("Failed to rename downloaded file"));
                          return;
                      }
                      if (finished)
                          finished(targetPath, {});
                  });
}
