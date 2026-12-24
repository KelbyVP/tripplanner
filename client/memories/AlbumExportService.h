#pragma once

#include "ITripRepository.h"
#include "capture/CaptureIndex.h"
#include "memories/JournalService.h"

#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

struct ClipTrim {
    int startMs{0};
    int endMs{0};
};

struct AlbumChapter {
    QString dayDate;
    QString title;
    QString narrative;
};

struct AlbumRecord {
    QString id;
    QString title;
    QString subtitle;
    QString audience;
    int targetLength{30};
    QString heroCaptureId;
    QStringList itemIds;
    QVector<AlbumChapter> chapters;
    QHash<QString, ClipTrim> clipTrims;
    bool webRevoked{false};
    QString webExpiresAt;
    QString lastWebExportDir;
};

struct PrintVendorProfile {
    QString id;
    QString displayName;
    double trimWidthIn{10.0};
    double trimHeightIn{8.0};
    double bleedIn{0.0};
    double photoBoxWidthIn{9.0};
    double photoBoxHeightIn{6.0};
};

struct LowDpiWarning {
    QString captureId;
    int pixelWidth{0};
    int pixelHeight{0};
    int effectiveDpi{0};
    QString message;
};

class AlbumExportService
{
public:
    explicit AlbumExportService(const QString &storageRoot = {});

    void setStorageRoot(const QString &storageRoot);
    QString storageRoot() const { return m_storageRoot; }
    QString filePath() const;

    static bool isValidAudience(const QString &audience);
    static bool isHeldBack(const CaptureRecord &rec);
    static bool isEligibleForAudience(const CaptureRecord &rec, const QString &audience);
    static std::optional<PrintVendorProfile> printVendorProfile(const QString &vendorId);
    static bool isEditorPackVendor(const QString &vendorId);

    QString createAlbum(const QString &title,
                        const QString &audience,
                        const QString &subtitle = {});
    bool updateAlbumMeta(const QString &albumId,
                         const QString &title,
                         const QString &subtitle);
    bool deleteAlbum(const QString &albumId);
    QVector<AlbumRecord> listAlbums() const;
    AlbumRecord getAlbum(const QString &albumId) const;
    QSet<QString> allLockedCaptureIds() const;

    bool setTargetLength(const QString &albumId, int targetLength);
    int autoPopulateAlbum(const QString &albumId,
                          const CaptureIndex *index,
                          const ITripRepository *repo = nullptr,
                          const JournalService *journals = nullptr);
    bool addAlbumItem(const QString &albumId,
                      const QString &captureId,
                      const CaptureIndex *index);
    bool removeAlbumItem(const QString &albumId, const QString &captureId);
    bool moveAlbumItem(const QString &albumId, int fromIndex, int toIndex);
    bool setHeroPhoto(const QString &albumId,
                      const QString &captureId,
                      const CaptureIndex *index);
    bool updateChapter(const QString &albumId,
                       const QString &dayDate,
                       const QString &title,
                       const QString &narrative);
    bool setClipTrim(const QString &albumId,
                     const QString &captureId,
                     int startMs,
                     int endMs,
                     const CaptureIndex *index = nullptr);

    QVector<LowDpiWarning> lowDpiWarnings(const QString &albumId,
                                          const QString &vendorId,
                                          const CaptureIndex *index) const;
    bool exportPrintPdf(const QString &albumId,
                        const QString &vendorId,
                        const QString &outputPdfPath,
                        const CaptureIndex *index) const;
    bool exportEditorPack(const QString &albumId,
                          const QString &vendorId,
                          const QString &outputDirPath,
                          const CaptureIndex *index) const;
    bool exportWebAlbum(const QString &albumId,
                        const QString &outputDirPath,
                        int expiresDays,
                        const CaptureIndex *index);
    bool revokeWebAlbum(const QString &albumId);

private:
    void ensureLoaded() const;
    bool persist() const;
    int indexOfAlbum(const QString &albumId) const;
    QVector<CaptureRecord> eligibleOrderedItems(const AlbumRecord &album,
                                                const CaptureIndex *index) const;

    QString m_storageRoot;
    mutable bool m_loaded{false};
    mutable QVector<AlbumRecord> m_albums;
};
