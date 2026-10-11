#pragma once

#include "platform/IPlatformServices.h"
#include "screening/ScreenVerdict.h"

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonValue>
#include <QPair>
#include <QString>
#include <QStringList>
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
    /// Pixels already match how the phone was held. Missing on older rows,
    /// which is what the landscape repair looks for.
    bool pixelsUpright{false};
    /// This build encoded the hold, or the repair has already decided.
    /// Tall buffers are not turned: a portrait hold is already upright.
    bool holdBaked{false};
    /// The capture-time display orientation (the display hold) for NEW takes
    /// only. A take captured this build records how the phone was held;
    /// historical tall files carry no such signal (absent -> 0) and are not
    /// turned. This is the persisted discriminator between a portrait-shaped
    /// sideways landscape and an upright portrait for future consumers.
    int holdDegrees{0};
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
    /// Brief 19 K10. The screening verdict, on this device only: it is never
    /// written to the wire and it is dropped on ingest. Absent means nobody has
    /// screened this item, which is not the same as clean.
    std::optional<ScreenVerdict> screen;
    QString importRoute;
    QString reviewState;
    QString trashAfter;
    QString backup;
    QString createdBy;
    QString remoteId;
};

/// Step 4.7. The outbound wire allow-list for a `CaptureRecord`. The ledger
/// serializer in the .cpp is the device's own record and carries the screening
/// trio; the wire is what a drain or a push would send, and it names every
/// field it may carry explicitly instead of taking the row apart field by
/// field at the call site. Nothing screening-shaped is on the list - there is
/// no `screens[]` array in the row at all - so what may leave is exactly what
/// is enumerated here, and adding a field to the struct changes nothing until
/// somebody answers for it on this list.
QStringList captureWireAllowList();

/// One field of the wire row, by name. `nullopt` refuses: the name is not on
/// the allow-list, and an unknown field fails closed rather than passing
/// through with whatever value it carried. A defined `QJsonValue` is a field
/// the row legitimately does not have this time (an unset `ship_offset_min`),
/// which the wire document simply omits - that is absence, not refusal.
std::optional<QJsonValue> captureWireField(const CaptureRecord &row, const QString &name);

/// The wire document for one row: exactly the allow-listed fields, and no
/// array anywhere, so no `screens[]` can form. If the allow-list and the
/// field switch above ever disagree, the whole row is refused rather than
/// emitted with a silent hole where a field should have been.
std::optional<QJsonObject> captureWireJson(const CaptureRecord &row);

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

class CaptureIndex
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
    virtual QVector<CaptureRecord> listVisible() const = 0;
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
    virtual int setScreenVerdicts(const QVector<QPair<QString, ScreenVerdict>> &verdicts);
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
    virtual QString mediaRoot() const { return {}; }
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

    /// Injected clock so trash_after and purgeExpired are deterministic.
    /// Invalid (the default) reads UTC now.
    void setNowForTest(const QDateTime &now);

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
