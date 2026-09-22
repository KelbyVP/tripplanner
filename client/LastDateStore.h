#pragma once

#include <QDate>
#include <QString>

/// Device-local last painted Today date. Client executes the write; Features
/// call these helpers and never name QSettings (keel storage_pattern).
namespace LastDateStore {

void save(const QDate &date);
QDate load();

} // namespace LastDateStore
