#pragma once

#include "SkinController.h"

// View models ask for the live skin here. They do not call
// SkinController::instance() themselves.
inline SkinController *skinSurface()
{
    return SkinController::instance();
}
