#include "DesktopDriveConsent.h"

#include <QDesktopServices>
#include <QUrl>

namespace DesktopDriveConsent {

bool openPage(const QString &url)
{
    return QDesktopServices::openUrl(QUrl(url));
}

} // namespace DesktopDriveConsent
