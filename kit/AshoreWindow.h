#pragma once

#include <QString>

#include <optional>

/// Brief 12 K2, K3, K5, K22. Pure: no QObject, no Qt UI type, no network, and
/// no parse or twelve-hour formatter of its own - the clock goes through
/// TimeDomain, which is the only file that spells the h12 wrap.
///
/// Lives in kit so Today and Ports (Client) share one sentence without a
/// Feature include from Client (Keel Rule 6).
namespace AshoreWindow {

/// The locked sentence, or empty. Empty is the whole of K5: there is no code
/// path that consumes one bound, so "ashore 8:00 -" is not representable.
///
/// Minutes, not HH:MM strings, on purpose. A string signature would put a
/// second parse on the paint path and would parse the same value again the
/// moment Brief 13 needs it for arithmetic.
QString format(std::optional<int> openMin, std::optional<int> closeMin);

} // namespace AshoreWindow
