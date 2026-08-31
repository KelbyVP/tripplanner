#pragma once

#include "platform/IPlatformServices.h"

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QVector>

#include <optional>

/// Brief 15 index.json entries[] row. Every schema key is a named field so a
/// round trip cannot drop an empty. No server_id: K33 keeps one remote key.

struct CaptureCoords {
    double lat{0};
    double lon{0};
};

struct CaptureRecord {
    QString id;
    QString kind;
    QString source;
    QString importFilename;
    QString importCapturedAt;
    QString importDevice;
    QString path;
    QString poster;
    int durationMs{0};
    QString sha256;
    qint64 bytes{0};
    QString mime;
    QString wallAt;
    QString shipAt;
    QString portAt;
    QString dayDate;
    QString dayId;
    QString occasionId;
    std::optional<CaptureCoords> coords;
    double fixAccuracyM{0};
    QString placeName;
    std::optional<int> shipOffsetMin;
    double clockConfidence{0};
    QString offsetSource;
    QString deviceLocalId;
    QString scopeKind;
    QString scopeId;
    QString caption;
    QString transcript;
    bool screened{false};
    QString screenState;
    QString importRoute;
    QString reviewState;
    QString trashAfter;
    QString backup;
    QString remoteId;
};

/// One clocks[] observation (K7). Anchors (K39) are not written here; they
/// survive a load because the ledger keeps the raw clocks array.
struct ClockObservation {
    QString id;
    QString entryId;
    QString deviceLocalId;
    QString segmentId;
    QString dayDate;
    int detectedOffsetMin{0};
    double confidence{0};
    QString source;
    QString observedAt;
    QString rowKind;
};

class CaptureIndex
{
public:
    virtual ~CaptureIndex() = default;
    virtual bool append(const CaptureRecord &row) = 0;
    virtual bool appendClock(const ClockObservation &obs) = 0;
    virtual QVector<CaptureRecord> listVisible() const = 0;
    virtual QVector<CaptureRecord> listTrash() const = 0;
    virtual CaptureRecord get(const QString &id) const = 0;
    virtual bool setCaption(const QString &id, const QString &text) = 0;
    virtual bool setTranscript(const QString &id, const QString &text) = 0;
    virtual bool confirmTrash(const QString &id) = 0;
    virtual bool restore(const QString &id) = 0;
    virtual int purgeExpired() = 0;
    virtual bool ingestRemote(const CaptureRecord &row, const QByteArray &bytes) = 0;
    virtual bool canPromote(const QString &id) const = 0;
};

/// Disk ledger at <root>/index.json. Tests inject a temp root; an empty root
/// does no I/O, matching LeaveByCache.
class FileCaptureIndex : public CaptureIndex
{
public:
    FileCaptureIndex(const QString &root, IPlatformServices &platform);

    /// Injected clock so trash_after and purgeExpired are deterministic.
    /// Invalid (the default) reads UTC now.
    void setNowForTest(const QDateTime &now);

    bool append(const CaptureRecord &row) override;
    bool appendClock(const ClockObservation &obs) override;
    QVector<CaptureRecord> listVisible() const override;
    QVector<CaptureRecord> listTrash() const override;
    CaptureRecord get(const QString &id) const override;
    bool setCaption(const QString &id, const QString &text) override;
    bool setTranscript(const QString &id, const QString &text) override;
    bool confirmTrash(const QString &id) override;
    bool restore(const QString &id) override;
    int purgeExpired() override;
    bool ingestRemote(const CaptureRecord &row, const QByteArray &bytes) override;
    bool canPromote(const QString &id) const override;

private:
    QString indexPath() const;
    QDateTime now() const;
    void ensureLoaded() const;
    bool save() const;
    void recoverUnmatched() const;
    QString mediaAbsolute(const QString &relative) const;

    QString m_root;
    IPlatformServices &m_platform;
    QDateTime m_nowOverride;
    mutable bool m_loaded{false};
    mutable bool m_blocked{false};
    mutable QVector<CaptureRecord> m_entries;
    mutable QVector<QJsonObject> m_clocks;
};
