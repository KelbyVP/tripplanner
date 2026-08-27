#pragma once

#include <QString>

/// Sync chip input. lastError is nonempty exactly when this is Failed.
enum class SyncState { Idle, Checking, Ready, Offline, Failed };

/// app-spec 5.2's sync strip, composed once for every screen that shows it.
///
/// Brief 13 C4. This lived in TodayViewModel.cpp's anonymous namespace, which
/// meant the second screen to want the strip - Leave-by - would have had to
/// carry its own glyph table, its own day-list-first rule and its own queued
/// tail. That is the twinning Kelby ruled a DRY defect on 2026-08-22, one
/// screen over. There is one body now, and both ViewModels call it.
///
/// Pure: no QObject, no Qt UI type, no repository pointer. The three inputs are
/// exactly what a repository can answer - state(), occasionState(), and how many
/// writes are still queued - so a caller cannot feed it anything else.
namespace SyncChip {

/// The strip, or an empty string when there is nothing to report.
///
/// `state` is the day-list channel and speaks first (Brief 11 K4): a calendar
/// that could not refresh makes every row on screen stale. `occasionState` is
/// the diary's own word, and any name nobody defined reads as Ready, so a typo
/// cannot invent a fault. `queued` appends a middle dot and the count when there
/// really is a backlog; zero is dropped rather than painted.
QString compose(SyncState state, const QString &occasionState, int queued);

} // namespace SyncChip
