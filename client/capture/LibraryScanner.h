#pragma once

#include "capture/CaptureIndex.h"
#include "capture/ClockSource.h"
#include "capture/StorageSource.h"
#include "capture/DayBinder.h"
#include "capture/DayShortlist.h"
#include "capture/DuplicateGrouper.h"
#include "media/IEyeClassifier.h"
#include "capture/FrameScore.h"
#include "capture/MediaImport.h"
#include "media/MediaInstant.h"
#include "capture/ScanState.h"
#include "platform/IPlatformServices.h"

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QVector>

#include <optional>

enum class LibraryAccess { Full, Partial, Legacy, Denied };

LibraryAccess resolveLibraryAccess(bool readMediaImages, bool readMediaVideo,
                                   bool visualUserSelected, bool readExternalStorage);

/// W3. What one pass knows about the MediaStore generation counter before it filters a row.
struct GenerationCursorInput {
    QString liveVersion;
    QString storedVersion;
    /// The highest GENERATION_ADDED this pass enumerated, over the whole library.
    qint64 liveMax{0};
    /// The highest GENERATION_ADDED any earlier pass enumerated (ScanState::generationSeen).
    qint64 seenHighWater{0};
    /// False when enumerate() handed back nothing, so liveMax measures nothing.
    bool sawRows{false};
    /// API 30 and later, where GENERATION_ADDED exists at all.
    bool generationPlatform{false};
};

/// True when the generation cursor is void and the pass must cover the whole trip window.
/// Two conditions, either alone sufficient (Brief 15 section 2, W3).
bool generationCursorVoid(const GenerationCursorInput &in);

struct LibraryItem {
    QString key;
    QString filename;
    QString mime;
    QString kind;
    /// The block-hash and chip replica: 64 px on the long edge, JPEG 70. Never a detector
    /// input -- see eyeStageImage() and D-19.
    QByteArray thumbnail;
    QByteArray bytes;
    qint64 bytesSize{0};
    qint64 generationAdded{0};
    qint64 dateAddedMs{0};
    qint64 dateTakenMs{0};
    QDateTime mtime;
    QString relativePath;
    bool isVideo{false};
    std::optional<CaptureCoords> coords;
    /// V1-V3 from a folder prefix parse. Empty bytes at open() must not demote this to V4.
    MediaInstant prefixInstant;
};

class LibraryScanner
{
public:
    virtual ~LibraryScanner() = default;
    virtual LibraryAccess access() const = 0;
    virtual bool requestAccess() = 0;
    virtual int promptCount() const = 0;
    virtual QString mediaStoreVersion() const = 0;
    virtual int apiLevel() const = 0;
    /// Desktop folder scan: no API level, or no MediaStore generation.
    bool isFolderMode() const;
    virtual QVector<LibraryItem> enumerate() const = 0;
    /// Full file bytes for one key. Enumerate may leave bytes empty (K38).
    virtual QByteArray loadBytes(const QString &key) const;
    /// Thumbnail bytes for one key. Enumerate may leave thumbnails empty for fast metadata-only scanning.
    virtual QByteArray loadThumbnail(const QString &key) const { Q_UNUSED(key); return {}; }
};

enum class ScanOutcome { Scanned, FallbackPicker };

struct ScanGateResult {
    LibraryAccess access{LibraryAccess::Denied};
    ScanOutcome outcome{ScanOutcome::FallbackPicker};
    bool toast{false};
    bool prompted{false};
};

struct ScanOffer {
    QString key;
    LibraryItem item;
    BindResult bind;
    MediaInstant instant;
    DuplicateGroup group;
    FrameSuggestion suggestion;
    DayShortlist shortlist;
};

class LibraryScan
{
public:
    void setScanner(LibraryScanner *scanner);
    void setState(ScanState *state);
    void setIndex(CaptureIndex *index);
    void setMediaRoot(const QString &root);
    void setPlatform(IPlatformServices *platform);
    void setStorage(StorageSource *storage);
    void setClock(ClockSource *clock);
    void setTrip(const TripWindow &trip);
    void setEye(IEyeClassifier *eye);

    QString mediaRoot() const { return m_mediaRoot; }
    QString toast() const { return m_toast; }
    QVector<ScanOffer> offers() const { return m_offers; }

    ScanGateResult open();
    ImportResult approve(const QString &key);

private:
    LibraryScanner *m_scanner{nullptr};
    ScanState *m_state{nullptr};
    CaptureIndex *m_index{nullptr};
    IPlatformServices *m_platform{nullptr};
    StorageSource *m_storage{nullptr};
    ClockSource *m_clock{nullptr};
    IEyeClassifier *m_eye{nullptr};
    TripWindow m_trip;
    QString m_mediaRoot;
    QString m_toast;
    QVector<ScanOffer> m_offers;
};
