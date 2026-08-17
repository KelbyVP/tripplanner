#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

/// On-device store keyed by (subject key, role). Holds bytes plus sha256
/// or a text blob. The pending-write queue is the same for both.
class AssetCache
{
public:
    /// Tests pass a temp path. Production passes AppDataLocation/<kind>.
    explicit AssetCache(const QString &root);

    /// Writes bytes and a manifest entry. Empty path on reject or I/O fail.
    QString write(const QString &key, const QString &role,
                  const QByteArray &bytes, const QString &sha256,
                  const QString &artworkId, int w, int h);

    /// Writes a text blob. False on empty text or I/O fail.
    bool writeText(const QString &key, const QString &role, const QString &text);

    /// Local path when the file exists and sha256 matches. Empty on miss.
    QString pathIfFresh(const QString &key, const QString &role,
                        const QString &expectedSha256);

    /// Local path when a manifest file is still on disk. Empty on miss.
    QString pathIfPresent(const QString &key, const QString &role);

    /// Cached text for (key, role). Empty on miss.
    QString textIfPresent(const QString &key, const QString &role) const;

    /// file:// URL for an existing local file. Empty otherwise.
    static QString fileUrl(const QString &path);

    /// Remember a create that could not reach the server. Dedupes by subject_key.
    void enqueuePending(const QJsonObject &request);
    QJsonArray pendingRequests() const;
    void savePending(const QJsonArray &requests);

private:
    QString m_root;
};
