#pragma once

#include <QStringList>
#include <functional>

/// Loads each path with QFontDatabase::addApplicationFont.
/// Returns false when any path returns -1. Failed paths go in `failed`.
bool loadFonts(const QStringList &paths, QStringList *failed = nullptr);

/// Loads the shipped Source Serif 4, Inter, and Dancing Script faces from qrc synchronously.
bool loadBundledFonts(QStringList *failed = nullptr);

/// Loads only Inter-Regular synchronously for immediate splash screen rendering (~30ms).
bool loadSplashFont(QStringList *failed = nullptr);

/// Loads the remaining fonts asynchronously off the startup path.
void loadRemainingFontsAsync(std::function<void(bool ok)> onDone = nullptr);

/// True when the journal serif, sans, and script families are in QFontDatabase.
bool journalFamiliesPresent();
