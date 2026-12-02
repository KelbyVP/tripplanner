#pragma once

#include "capture/LibraryScanner.h"

/// Whether a library pass may run, and the names the scan state stores.
QString libraryAccessName(LibraryAccess access);
bool libraryCanScan(LibraryAccess access);
