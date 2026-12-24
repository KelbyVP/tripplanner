#pragma once

#include "IClock.h"
#include "media/CaptureRecord.h"
#include "media/ICaptureCatalog.h"
#include "platform/IPlatformServices.h"

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QPair>
#include <QString>
#include <QVector>

#include <mutex>
#include <optional>

constexpr int kCaptionMaxChars = 500;
constexpr int kTrashRetentionDays = 7;

/// One clocks[] row. Observation (K7) or anchor (K39). Same array, no
/// second store. Anchor fields stay empty on an observation.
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
    QString bootId;
    qint64 monoMs{0};
    qint64 wallMs{0};
    qint64 trustedMs{0};
    QString trustedSource;
    qint64 uncertaintyMs{0};
    int tzOffsetMin{0};
    std::optional<int> shipOffsetMin;
};

class CaptureIndex : public ICaptureCatalog
{
public:
    virtual ~CaptureIndex() = default;
    virtual bool append(const CaptureRecord &row) = 0;
    virtual bool appendClock(const ClockObservation &obs) = 0;
    /// Caller fills row.bytes and row.sha256 first. Does not rehash.
    virtual bool commitFile(CaptureRecord row,
                            const QByteArray &bytes,
                            const QByteArray &poster,
                            const QString &srcPath,
                            const ClockObservation &clock) = 0;
    virtual QVector<ClockObservation> listClocks() const = 0;
    QVector<CaptureRecord> listVisible() const override = 0;
    virtual QVector<CaptureRecord> listTrash() const = 0;
    virtual CaptureRecord get(const QString &id) const = 0;
    virtual bool setCaption(const QString &id, const QString &text) = 0;
    /// Turn photos saved on their side. Returns how many files changed.
    virtual int repairSidewaysLandscapes() { return 0; }
    /// Photos with no fix take this GPS place. Returns how many rows changed.
    virtual int fillEmptyPlaces(double lat, double lon, const QString &place) { return 0; }
    virtual bool setTranscript(const QString &id, const QString &text) = 0;
    /// Brief 19 PR 6, K10. Record what the screening pass decided about one row,
    /// on this device only. It also settles the Brief 15 `screened` /
    /// `screen_state` pair, which had no writer at all until screening had an
    /// owner - `canPromote` asked about a state nothing ever set, so it was
    /// false for every row that has ever existed.
    virtual bool setScreenVerdict(const QString &id, const ScreenVerdict &verdict) = 0;
    /// Record a whole screening pass at once, and answer how many rows it
    /// reached. The default is a loop over the one above, which is correct; the
    /// disk ledger overrides it to write the file once. A gallery opening on a
    /// day screens every item on it, and one full rewrite of index.json per item
    /// is quadratic in the size of the library for a result that is one pass.
    int setScreenVerdicts(const QVector<QPair<QString, ScreenVerdict>> &verdicts) override;
    /// The backup plan's only writer. Decides one row's `backup`. The base
    /// default refuses, and the derived ledger overrides to persist. The base
    /// default does not promise rollback: a caller that needs rollback on a
    /// refused save uses the derived implementation, which guarantees it.
    virtual bool setBackupState(const QString &id, const QString &state) { return false; }
    /// Record a whole backup pass at once. The default is a loop over the one
    /// above; the disk ledger overrides to write the file once and roll back
    /// the whole pass on a failed save.
    virtual int setBackupStates(const QVector<QPair<QString, QString>> &states);
    virtual bool confirmTrash(const QString &id) = 0;
    virtual bool restore(const QString &id) = 0;
    virtual int purgeExpired() = 0;
    virtual bool ingestRemote(const CaptureRecord &row, const QByteArray &bytes) = 0;
    virtual bool canPromote(const QString &id) const = 0;
    virtual bool promoteShared(const QString &id, const QString &targetScope)
    {
        Q_UNUSED(id);
        Q_UNUSED(targetScope);
        return false;
    }
    virtual bool revokeShared(const QString &id)
    {
        Q_UNUSED(id);
        return false;
    }
    QString mediaRoot() const override { return {}; }
    virtual bool isProtected(const QString &) const { return false; }
    virtual QVector<QJsonObject> tombstones() const { return {}; }
    virtual QVector<QJsonObject> conflicts() const { return {}; }
};

/// Disk ledger at <root>/index.json. Tests inject a temp root; an empty root
/// does no I/O, matching LeaveByCache.
class FileCaptureIndex : public CaptureIndex
{
public:
    FileCaptureIndex(const QString &root, IPlatformServices &platform);

    /// Copies `clock.utcNow()` and reads that until the next call. The default
    /// is `systemClock()`.
    void setClock(const IClock &clock);

    bool append(const CaptureRecord &row) override;
    bool appendClock(const ClockObservation &obs) override;
    bool commitFile(CaptureRecord row,
                    const QByteArray &bytes,
                    const QByteArray &poster,
                    const QString &srcPath,
                    const ClockObservation &clock) override;
    QVector<ClockObservation> listClocks() const override;
    QVector<CaptureRecord> listVisible() const override;
    QVector<CaptureRecord> listTrash() const override;
    CaptureRecord get(const QString &id) const override;
    bool setCaption(const QString &id, const QString &text) override;
    int repairSidewaysLandscapes() override;
    int fillEmptyPlaces(double lat, double lon, const QString &place) override;
    bool setTranscript(const QString &id, const QString &text) override;
    bool setScreenVerdict(const QString &id, const ScreenVerdict &verdict) override;
    int setScreenVerdicts(const QVector<QPair<QString, ScreenVerdict>> &verdicts) override;
    bool setBackupState(const QString &id, const QString &state) override;
    int setBackupStates(const QVector<QPair<QString, QString>> &states) override;
    bool confirmTrash(const QString &id) override;
    bool restore(const QString &id) override;
    int purgeExpired() override;
    bool ingestRemote(const CaptureRecord &row, const QByteArray &bytes) override;
    bool canPromote(const QString &id) const override;
    bool promoteShared(const QString &id, const QString &targetScope) override;
    bool revokeShared(const QString &id) override;
    QString mediaRoot() const override;
    bool isProtected(const QString &id) const override;
    QVector<QJsonObject> tombstones() const override;
    QVector<QJsonObject> conflicts() const override;
    void setAuthedUserId(const QString &userId);

private:
    QString indexPath() const;
    QDateTime now() const;
    void ensureLoaded() const;
    bool save() const;
    void recoverUnmatched() const;
    QString mediaAbsolute(const QString &relative) const;

    mutable std::recursive_mutex m_mutex;
    QString m_root;
    IPlatformServices &m_platform;
    QDateTime m_nowOverride;
    mutable bool m_loaded{false};
    mutable bool m_blocked{false};
    mutable QVector<CaptureRecord> m_entries;
    mutable QVector<QJsonObject> m_clocks;
    mutable QVector<QJsonObject> m_tombstones;
    mutable QVector<QJsonObject> m_conflicts;
    QString m_authedUserId;
};
