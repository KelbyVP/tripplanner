#pragma once

#include "media/CaptureRecord.h"
#include "media/ScreenVerdict.h"

#include <QJsonObject>

/// Decode half of the capture ledger. Encoding stays with the file writer.
namespace CaptureRecordCodec {

CaptureRecord fromJson(const QJsonObject &json);
void apply(CaptureRecord &row, const ScreenVerdict &verdict);

} // namespace CaptureRecordCodec
