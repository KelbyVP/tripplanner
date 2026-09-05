#pragma once

#include <kvp/core/result.h>
#include <kvp/store/recordstore.h>

#include <QString>

/// What one import moved.
struct CaptureImportSummary
{
    int media = 0;
    int clocks = 0;
};

/// TDD 01 Phase 5 step 5.1's exit condition: a Brief 15 `index.json` into the
/// shared store.
///
/// All or nothing, on both halves. Every row is checked against the injected
/// schema before any row is written, and the rows that pass go in as one
/// `IRecordStore::upsertAll` batch, so neither a ledger with one bad entry nor
/// a store that cannot take the write leaves anything behind - a half import is
/// the worst of the three outcomes, because it looks like a success to the next
/// caller.
///
/// Idempotent: rows are upserted on the ledger's own id, so importing twice
/// leaves one row per id.
///
/// Fails closed on everything it does not understand. A missing ledger is
/// `FileMissing`; bytes that do not parse, an `entries`/`clocks` key that is
/// not an array, a row that is not an object, and a row the schema refuses are
/// all `Parse`. A `tombstones` or `conflicts` row is refused by name rather
/// than dropped: nothing writes one today, and step 5.3 owns them, so the
/// refusal is what will say so on the day it lands.
kvp::Result<CaptureImportSummary> importCaptureIndex(const QString &indexPath,
                                                     kvp::store::IRecordStore &store);
