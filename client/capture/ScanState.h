#pragma once

#include <QHash>
#include <QString>
#include <QVector>

struct WindowsFileIdentity {
    qint64 bytes{0};
    qint64 mtimeMs{0};
    QString sha256;
};

struct WindowsFolderState {
    QString root;
    QHash<QString, WindowsFileIdentity> seen;
};

class ScanState
{
public:
    explicit ScanState(const QString &root);

    QString path() const;
    bool load();
    bool save() const;

    QString accessLevel() const;
    void setAccessLevel(const QString &level);
    QString promptRefusedAt() const;
    void setPromptRefusedAt(const QString &iso);
    bool hasRefusedPrompt() const;

    QString watermarkKind() const;
    void setWatermarkKind(const QString &kind);
    QString mediaStoreVersion() const;
    void setMediaStoreVersion(const QString &version);
    qint64 generationAdded() const;
    void setGenerationAdded(qint64 mark);
    /// W3. The highest GENERATION_ADDED any pass has enumerated, approved or not. It is not
    /// the import watermark: `generationAdded` is what an approval advanced, this is what the
    /// library showed. A live maximum below it means the counter moved backwards.
    qint64 generationSeen() const;
    void setGenerationSeen(qint64 mark);
    qint64 dateAddedMark() const;
    void setDateAddedMark(qint64 mark);

    QVector<WindowsFolderState> windowsFolders() const;
    void setWindowsFolders(const QVector<WindowsFolderState> &folders);
    bool windowsIsNew(const QString &root, const QString &rel, qint64 bytes,
                      qint64 mtimeMs, const QString &sha) const;
    void markWindowsSeen(const QString &root, const QString &rel, qint64 bytes,
                         qint64 mtimeMs, const QString &sha);

private:
    QString m_root;
    QString m_accessLevel{QStringLiteral("denied")};
    QString m_promptRefusedAt;
    QString m_watermarkKind{QStringLiteral("generation")};
    QString m_mediaStoreVersion;
    qint64 m_generationAdded{0};
    qint64 m_generationSeen{0};
    qint64 m_dateAddedMark{0};
    QVector<WindowsFolderState> m_windowsFolders;
    mutable bool m_loaded{false};
};
