#include "backup/DriveUploadEngine.h"

namespace DriveUploadEngine {

Step plan(const CaptureRecord &row, qint64 freeBytes)
{
    if (row.backup == QLatin1String("uploaded"))
        return Step::SkipUploaded;
    if (freeBytes >= 0 && row.bytes > freeBytes)
        return Step::TooLarge;
    return Step::Send;
}

} // namespace DriveUploadEngine
