#pragma once

#include "store/DeviceSchema.h"

#include <kvp/store/recordstore.h>

#include <QString>

#include <optional>

/// TDD 01 Phase 3 step 3.5. This device's durable state, in one place.
///
/// It owns the two halves that have to be kept together and were previously
/// kept apart: the declaration (`DeviceSchema::Provider`) and the store over it
/// (`kvp::store::FileRecordStore`, which holds the provider by reference and
/// must not outlive it). A caller that built the two itself could get the
/// lifetime wrong once and read freed memory on a crossing; there is nothing to
/// get wrong here.
///
/// An EMPTY ROOT is a store that never writes and never hits - the same
/// promise `LeaveByCache` already made - because the alternative is dropping
/// files beside whatever the working directory happens to be. It is enforced
/// one layer down: `FileRecordStore` refuses every call when its root is empty,
/// so this class does not repeat the check in a second place.
class DeviceStore
{
public:
    /// Tests pass a temp path. Production passes AppDataLocation + a subject
    /// directory. The path is made absolute so two callers spelling one
    /// directory two ways still name one file.
    explicit DeviceStore(const QString &root);

    /// Not copied and not moved. The store below holds the provider beside it
    /// BY REFERENCE, so a copy would point at the original's member and a move
    /// would leave a dangling one - the class exists to make that impossible,
    /// not to make it subtle.
    DeviceStore(const DeviceStore &) = delete;
    DeviceStore &operator=(const DeviceStore &) = delete;

    /// Points the same store at another directory. A caller that re-roots
    /// (LeaveByViewModel does, once, from its own setter) needs this rather
    /// than assignment for the reason above.
    void setRoot(const QString &root);

    QString root() const;

    /// `<root>/<collection>.json`, absolute. Empty for an empty root, so no
    /// caller can be handed a path that names no file.
    QString pathFor(const QString &collection) const;

    kvp::store::IRecordStore &records();
    const kvp::store::IRecordStore &records() const;

private:
    QString m_root;
    DeviceSchema::Provider m_schema;
    /// Always engaged. An optional only because `FileRecordStore` takes its
    /// root at construction, so re-rooting means building another one over the
    /// same provider.
    std::optional<kvp::store::FileRecordStore> m_store;
};
