#pragma once

#include <QString>

/// K10's one threshold, spelled once, beside the one function that reads it.
/// Public because the demo lever needs a slack that lands in each band, and a
/// hand-written 30 over there would be a second copy of this boundary.
constexpr int kCalmFromMin = 30;

/// Brief 14 K9 reuses this ladder over a stored slack_minutes with no live
/// clock. >= kCalmFromMin -> ok, >= 0 -> warn, else alert (K10).
QString ladderOf(int slackMin);
