#include "AppMode.h"

namespace {

bool g_lookLock = false;

}

void AppMode::setLookLock(bool on)
{
    g_lookLock = on;
}

bool AppMode::lookLock()
{
    return g_lookLock;
}
