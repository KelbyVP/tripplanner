#pragma once

#include <kvp/store/schema.h>

#include <QString>
#include <QStringList>

#include <optional>

/// TDD 01 Phase 5 step 5.1. The injected declaration of the two collections a
/// Brief 15 `index.json` holds, for the shared kvp_store.
///
/// This is TripPlanner's schema, not the library's: `store` is generic and
/// knows no collection of its own, which is exactly why the provider is
/// injected. Every field name here is a key `CaptureIndex.cpp`'s
/// `recordToJson` / `clockToJson` actually writes, and
/// `tst_capture_index_import.cpp` drives the real ledger rather than a fixture
/// so a rename on either side fails the gate instead of drifting.
///
/// `screen` is declared and imported. Brief 19 K10 keeps the verdict off the
/// WIRE, and this store is on the device; the allow-list that strips it lives
/// on the push route (TDD step 4.7, which ships with 3.6).
namespace CaptureSchema {

/// Collection names. Functions rather than constants so a caller cannot get a
/// static-initialisation order between two translation units.
QString media();
QString clocks();

class Provider final : public kvp::store::SchemaProvider
{
public:
    QStringList collections() const override;
    std::optional<kvp::store::CollectionSchema> schemaFor(
        const QString &collection) const override;
};

} // namespace CaptureSchema
