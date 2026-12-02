#pragma once

#include "media/CaptureRecord.h"

/// The one decision startPass and drain share: skip a row already uploaded,
/// hold a row that does not fit, or send it.
namespace DriveUploadEngine {

enum class Step { Send, SkipUploaded, TooLarge };

Step plan(const CaptureRecord &row, qint64 freeBytes);

} // namespace DriveUploadEngine
