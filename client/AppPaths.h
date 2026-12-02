#pragma once

#include <QString>

/// The one resolver of writable locations. `app/main.cpp` calls `resolve()`
/// once. A caller that runs before that, including a test, still reads the
/// current QStandardPaths answer.
namespace AppPaths {

void resolve();
QString appData();
QString cache();
QString temp();

} // namespace AppPaths
