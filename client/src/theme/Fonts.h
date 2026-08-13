#pragma once

#include <QStringList>

/// Loads each path with QFontDatabase::addApplicationFont.
/// Returns false when any path returns -1. Failed paths go in `failed`.
bool loadFonts(const QStringList &paths, QStringList *failed = nullptr);

/// Loads the shipped Source Serif 4 and Inter faces from qrc.
bool loadBundledFonts(QStringList *failed = nullptr);

/// True when both journal families are in QFontDatabase.
bool journalFamiliesPresent();
