#pragma once

/// Look-lock and the other process-wide launch modes. The skin paints from
/// this. It does not store the mode itself.
class AppMode
{
public:
    static void setLookLock(bool on);
    static bool lookLock();
};
