#pragma once

#include "store/ScopedCatalogStore.h"

#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>

/// Who wrote the row the store is about to persist.
///
/// A remote apply must not look like a traveler edit. The ledger below is what
/// a later refresh uses to tell those apart.
enum class CatalogWriteOrigin { Local, Remote };

/// Per-row sync ledger for one scoped catalog, stored in `catalog_meta`.
///
/// The row itself is the traveler's copy. This record says whether that copy
/// still has to be pushed (`dirty`), whether the server has been shown the id
/// (`acked`), whether a successful push is waiting for a pull to echo it
/// (`echo` plus `updated`), and whether the traveler deleted it (`tomb`).
///
/// A view over one store. It does not outlive that store.
class CatalogSyncMarks
{
public:
    explicit CatalogSyncMarks(ScopedCatalogStore &store);

    bool dirty(const QString &id) const;
    bool acked(const QString &id) const;
    bool tombstoned(const QString &id) const;
    bool awaitingEcho(const QString &id) const;
    int generation(const QString &id) const;
    QString updated(const QString &id) const;
    QStringList tombstones() const;

    /// Traveler create or edit. Bumps the generation, marks the row dirty, and
    /// clears a tombstone so an undo can be pushed again. Keeps `acked` when
    /// the server already has the id, so the next push is an update.
    int noteLocal(const QString &id);

    /// Accepted a pulled row. Clears dirty and echo. A tombstone is left
    /// alone, so a refresh cannot resurrect a deleted id.
    void noteRemote(const QString &id, const QString &remoteUpdated);

    /// The server answered a push of `generation`. A newer local edit, or a
    /// delete that landed while the push was in flight, is left alone.
    void ackIfGeneration(const QString &id, int generation, const QString &serverUpdated);

    /// A create came back "already exists". The id is on the server; the local
    /// edit is still dirty and must go out as an update.
    void noteServerHasRow(const QString &id);

    /// Traveler delete. The row is gone locally and must stay gone until a
    /// pull no longer lists it.
    int noteTombstone(const QString &id);

    /// Drop tombstones the server did not list. A successful pull is the only
    /// caller: a failed list must not look like "the server forgot them".
    void forgetMissingTombstones(const QSet<QString> &remoteIds);

    /// The server answered DELETE with 404, so that row is already gone.
    /// Removes the mark only when it is still a tombstone. An undo that cleared
    /// the tombstone while the delete was in flight keeps its new mark.
    void dropTombstone(const QString &id);

    void clear();

private:
    QJsonObject load() const;
    void save(const QJsonObject &all);
    static QJsonObject rowOf(const QJsonObject &all, const QString &id);

    ScopedCatalogStore &m_store;
};
