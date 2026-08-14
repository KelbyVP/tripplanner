#pragma once

#include <QByteArray>
#include <QString>

/// On-device artwork files plus a manifest keyed by subject_key|role.
class ArtworkCache
{
public:
    /// Tests pass a temp path. Production passes AppDataLocation/artwork.
    explicit ArtworkCache(const QString &root);

    /// Writes bytes and a manifest entry. Empty path on reject or I/O fail.
    QString write(const QString &key, const QString &role,
                  const QByteArray &bytes, const QString &sha256,
                  const QString &artworkId, int w, int h);

    /// Local path when the file exists and sha256 matches. Empty on miss.
    QString pathIfFresh(const QString &key, const QString &role,
                        const QString &expectedSha256);

    /// file:// URL for an existing local file. Empty otherwise.
    static QString fileUrl(const QString &path);

private:
    QString m_root;
};
