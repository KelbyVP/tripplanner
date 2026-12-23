#pragma once

#include "sync/WriteQueue.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVector>

/// TDD 01 Phase 5 step 5.3, the client half of the contested-fields rule.
///
/// Stores the full queue of unresolved contested entities so multiple conflicts
/// can be navigated (`nextConflict` / `previousConflict`), discussed (`addReply`),
/// and reopened (`reopen`) if dismissed with `Esc`. Never writes
/// `conflicts.resolution` or `participants`, and never subtracts from
/// `contested_fields`.
class ContestedSheetModel : public QObject
{
    Q_OBJECT
public:
    struct ContestedEntity {
        QString collection;
        QJsonObject row;
    };

    explicit ContestedSheetModel(QObject *parent = nullptr);
    explicit ContestedSheetModel(WriteQueue &queue, QObject *parent = nullptr);

    Q_PROPERTY(QStringList contestedFields READ contestedFields NOTIFY contestedFieldsChanged)
    Q_PROPERTY(QString lastRefusal READ lastRefusal NOTIFY lastRefusalChanged)
    Q_PROPERTY(bool hasContest READ hasContest NOTIFY hasContestChanged)
    Q_PROPERTY(int conflictCount READ conflictCount NOTIFY queueChanged)
    Q_PROPERTY(int currentConflictIndex READ currentConflictIndex NOTIFY queueChanged)
    Q_PROPERTY(QString currentEntityLabel READ currentEntityLabel NOTIFY queueChanged)
    Q_PROPERTY(QString queuePositionLine READ queuePositionLine NOTIFY queueChanged)
    Q_PROPERTY(bool sheetVisible READ sheetVisible NOTIFY sheetVisibleChanged)

    /// Not owned; must outlive this. A null queue refuses every proposal.
    void setWriteQueue(WriteQueue *queue);

    /// The one sheet the app paints. Sync wiring finds it here. Not owned.
    static void install(ContestedSheetModel *model);
    static ContestedSheetModel *installed();

    /// Load one synced row and the conflict rows that contest its fields.
    void load(const QString &collection, const QJsonObject &row, const QJsonArray &conflicts);

    /// The fields the server marked contested on this row (§6.9 `contested_fields`).
    QStringList contestedFields() const;

    /// True when the loaded row has at least one contested field.
    bool hasContest() const;

    int conflictCount() const { return m_entities.size(); }
    int currentConflictIndex() const { return m_currentIndex; }
    QString currentEntityLabel() const;
    QString queuePositionLine() const;
    bool sheetVisible() const { return m_sheetVisible && hasContest(); }

    /// One landed pull answer, `{collection, rows: [{uuid, rev, values}]}`.
    /// Stores all open contested entities and focuses index 0.
    void takePull(const QJsonArray &collections);

    /// The side-by-side versions for one contested field.
    Q_INVOKABLE QVariantList versions(const QString &field) const;

    /// Discussion replies for one contested field (`{ by, at, text }`).
    Q_INVOKABLE QVariantList replies(const QString &field) const;

    /// Appends a traveler reply to the discussion thread for `field`.
    Q_INVOKABLE bool addReply(const QString &field, const QString &author, const QString &text);

    Q_INVOKABLE void nextConflict();
    Q_INVOKABLE void previousConflict();
    Q_INVOKABLE void selectConflict(int index);
    Q_INVOKABLE void dismiss();
    Q_INVOKABLE void reopen();

    /// A tap is a PROPOSAL, not a resolution.
    Q_INVOKABLE bool propose(const QString &field, const QJsonValue &value);
    Q_INVOKABLE bool propose(const QString &field, const QVariant &value);

    /// Why the last `propose` was refused. Empty after one that was taken.
    QString lastRefusal() const;

signals:
    void contestedFieldsChanged();
    void lastRefusalChanged();
    void hasContestChanged();
    void queueChanged();
    void sheetVisibleChanged();
    void repliesChanged();
    /// A proposal was queued. `collection` is the entity the write belongs to.
    void proposalQueued(const QString &collection);
    void replyAdded(const QString &entityRef, const QString &field,
                    const QString &author, const QString &text);

private:
    void applyCurrentEntity();
    QString activeEntityRef() const;

    WriteQueue *m_queue{nullptr};
    QVector<ContestedEntity> m_entities;
    int m_currentIndex{0};
    bool m_sheetVisible{false};
    QString m_collection;
    QJsonObject m_row;
    QJsonArray m_conflicts;
    QHash<QString, QVariantList> m_localReplies;
    QString m_refusal;
};
