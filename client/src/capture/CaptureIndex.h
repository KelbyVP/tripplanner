#pragma once

#include "ClockAnchor.h"

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QVector>

class IPlatformServices;

struct CaptureRecord {
    QString id;
    QString kind;
    QString source;
    QString importFilename;
    QString importCapturedAt;
    QString importDevice;
    QString path;
    QString poster;
    qint64 durationMs{0};
    QString sha256;
    qint64 bytes{0};
    QString mime;
    QDateTime wallAt;
    QDateTime shipAt;
    QString portAt;
    QString dayDate;
    QString dayId;
    QString occasionId;
    bool hasCoords{false};
    double lat{0.0};
    double lon{0.0};
    double fixAccuracyM{0.0};
    QString placeName;
    int shipOffsetMin{0};
    double clockConfidence{0.0};
    QString offsetSource;
    QString deviceLocalId;
    QString scopeKind;
    QString scopeId;
    QString caption;
    QString transcript;
    bool screened{false};
    QString screenState;
    QString importRoute;
    qint64 generationAdded{0};
    QString folderRoot;
    QString reviewState;
    QDateTime trashAfter;
    QString backup;
    QString remoteId;
};

struct ClockObservation {
    QString id;
    QString entryId;
    QString deviceLocalId;
    QString segmentId;
    QString dayDate;
    int detectedOffsetMin{0};
    double confidence{0.0};
    QString source;
    QDateTime observedAt;
};

class CaptureIndex
{
public:
    virtual ~CaptureIndex();
    virtual bool append(const CaptureRecord &row) = 0;
    virtual bool appendClock(const ClockObservation &obs) = 0;
    virtual QVector<CaptureRecord> listVisible() const = 0;
    virtual QVector<CaptureRecord> listTrash() const = 0;
    virtual CaptureRecord get(const QString &id) const = 0;
    virtual bool setCaption(const QString &id, const QString &text) = 0;
    virtual bool confirmTrash(const QString &id) = 0;
    virtual bool restore(const QString &id) = 0;
    virtual int purgeExpired() = 0;
    virtual bool ingestRemote(const CaptureRecord &row, const QByteArray &bytes) = 0;
    virtual CaptureRecord findBySha256(const QString &sha256) const = 0;
    virtual bool setTranscript(const QString &id, const QString &text) = 0;
    virtual bool appendAnchor(const ClockAnchor &anchor) = 0;
    virtual QVector<ClockAnchor> anchors() const = 0;
};

/// Disk ledger under an injected root. Tests pass a temp directory.
class FileCaptureIndex : public CaptureIndex
{
public:
    FileCaptureIndex(const QString &root, const IPlatformServices &platform);

    /// AppDataLocation/captures after org and app are set. Does not create it.
    static QString defaultRoot();

    QString lastEvent() const;
    QVector<ClockObservation> clocks() const;
    void setNow(const QDateTime &now);

    bool append(const CaptureRecord &row) override;
    bool appendClock(const ClockObservation &obs) override;
    QVector<CaptureRecord> listVisible() const override;
    QVector<CaptureRecord> listTrash() const override;
    CaptureRecord get(const QString &id) const override;
    bool setCaption(const QString &id, const QString &text) override;
    bool confirmTrash(const QString &id) override;
    bool restore(const QString &id) override;
    int purgeExpired() override;
    bool ingestRemote(const CaptureRecord &row, const QByteArray &bytes) override;
    CaptureRecord findBySha256(const QString &sha256) const override;
    bool setTranscript(const QString &id, const QString &text) override;
    bool appendAnchor(const ClockAnchor &anchor) override;
    QVector<ClockAnchor> anchors() const override;

private:
    bool load();
    bool save();
    void recoverUnmatched();
    QDateTime now() const;
    int indexOfId(const QString &id) const;
    int indexOfRemote(const QString &remoteId) const;
    void applyWriteDefaults(CaptureRecord *row) const;
    QString plannedMediaRel(const CaptureRecord &row) const;
    QString writeMediaTemp(const CaptureRecord &row, const QByteArray &bytes) const;
    bool commitMedia(const QString &rel) const;
    void abortMedia(const QString &rel) const;
    void removeRel(const QString &rel) const;

    QString m_root;
    QString m_deviceId;
    QString m_lastEvent;
    QDateTime m_now;
    QVector<CaptureRecord> m_entries;
    QVector<ClockObservation> m_clocks;
    QVector<ClockAnchor> m_anchors;
};
