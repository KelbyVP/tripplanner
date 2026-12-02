#pragma once

#include "DayIdentity.h"

#include <QJsonObject>

/// The last-good calendar record. The writer lives beside the projector so
/// the file and the live row name the same server fields.
namespace DayIdentityRecord {

QJsonObject toJson(const DayIdentitySnapshot &snapshot);

} // namespace DayIdentityRecord
