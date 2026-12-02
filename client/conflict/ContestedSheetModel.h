#pragma once

#include "sync/WriteQueue.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>

/// TDD 01 Phase 5 step 5.3, the client half of the contested-fields rule.
///
/// The server built the resolution path (D-3); this is the surface that paints
/// it. It reads one synced row's `contested_fields`, presents the contesting
/// versions side by side, and turns a tap into a PROPOSAL rather than a
/// resolution: the chosen value is queued through the ordinary sync push, and
/// the server's `decideConflictClose` does the settling.
///
/// It is deliberately the smallest surface the written rule needs. It never
/// writes `conflicts.resolution`, `conflicts.participants`, and never subtracts
/// from `contested_fields` — clearing happens only when the server subtracts on
/// a settling push.
class ContestedSheetModel : public QObject
{
    Q_OBJECT
public:
    explicit ContestedSheetModel(QObject *parent = nullptr);
    explicit ContestedSheetModel(WriteQueue &queue, QObject *parent = nullptr);

    Q_PROPERTY(QStringList contestedFields READ contestedFields NOTIFY contestedFieldsChanged)
    Q_PROPERTY(QString lastRefusal READ lastRefusal NOTIFY lastRefusalChanged)
    Q_PROPERTY(bool hasContest READ hasContest NOTIFY hasContestChanged)

    /// Not owned; must outlive this. A null queue refuses every proposal.
    void setWriteQueue(WriteQueue *queue);

    /// The one sheet the app paints. Sync wiring finds it here. Not owned.
    static void install(ContestedSheetModel *model);
    static ContestedSheetModel *installed();

    /// Load one synced row and the conflict rows that contest its fields.
    /// `row` carries `id`, `rev` and `contested_fields`; `conflicts` are the
    /// `conflicts` rows whose `entity_ref` is `<collection>/<record id>`.
    void load(const QString &collection, const QJsonObject &row, const QJsonArray &conflicts);

    /// The fields the server marked contested on this row (§6.9 `contested_fields`).
    QStringList contestedFields() const;

    /// True when the loaded row has at least one contested field.
    bool hasContest() const;

    /// One landed pull answer, `{collection, rows: [{uuid, rev, values}]}`.
    /// Open conflict rows and the contested entity they name become the sheet.
    void takePull(const QJsonArray &collections);

    /// The side-by-side versions for one contested field. Each entry is a map
    /// of `{ field, by, at, value }` — the author and time the versions carry,
    /// so a screen shows who entered what and when. Only open rows
    /// (`resolution` empty) for this entity contribute.
    Q_INVOKABLE QVariantList versions(const QString &field) const;

    /// A tap is a PROPOSAL, not a resolution. It enqueues the chosen value
    /// through the ordinary sync push (`WriteProject` + `WriteQueue`) and
    /// returns whether the write was taken. It never touches
    /// `conflicts.resolution` or `participants`. Refused when there is no queue
    /// or the field is not contested; `lastRefusal()` then says why.
    Q_INVOKABLE bool propose(const QString &field, const QJsonValue &value);
    Q_INVOKABLE bool propose(const QString &field, const QVariant &value);

    /// Why the last `propose` was refused. Empty after one that was taken.
    QString lastRefusal() const;

signals:
    void contestedFieldsChanged();
    void lastRefusalChanged();
    void hasContestChanged();
    /// A proposal was queued. `collection` is the entity the write belongs to.
    void proposalQueued(const QString &collection);

private:
    WriteQueue *m_queue{nullptr};
    QString m_collection;
    QJsonObject m_row;
    QJsonArray m_conflicts;
    QString m_refusal;
};
