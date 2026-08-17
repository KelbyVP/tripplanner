#pragma once

#include <QHash>
#include <QString>
#include <QVector>

struct FolderSeenEntry {
    qint64 bytes{0};
    qint64 mtime{0};
    QString sha256;
};

/// Cursor only. The media ledger ignores this file.
class ScanState
{
public:
    static ScanState load(const QString &path);
    bool save(const QString &path) const;

    QString accessLevel;
    QString promptRefusedAt;
    QString watermarkKind{QStringLiteral("generation")};
    QString mediaStoreVersion;
    qint64 generationAdded{0};
    qint64 dateAddedMark{0};
    QStringList windowsFolders;
    QHash<QString, QHash<QString, FolderSeenEntry>> seen;

    bool identitySeen(const QString &root, const QString &rel, qint64 bytes,
                      const QString &sha256) const;
    void rememberIdentity(const QString &root, const QString &rel, qint64 bytes,
                          qint64 mtime, const QString &sha256);
};
