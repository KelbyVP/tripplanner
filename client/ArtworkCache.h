#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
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

    /// Local path when a manifest file is still on disk. Empty on miss.
    QString pathIfPresent(const QString &key, const QString &role);

    /// file:// URL for an existing local file. Empty otherwise.
    static QString fileUrl(const QString &path);

    /// Remember a create that could not reach the server. Dedupes by subject_key.
    void enqueuePending(const QJsonObject &request);
    QJsonArray pendingRequests() const;
    void savePending(const QJsonArray &requests);

private:
    QString m_root;
};
