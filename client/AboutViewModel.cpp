#include "AboutViewModel.h"

#include <QCoreApplication>

QString AboutViewModel::title() const
{
    return QStringLiteral("About");
}

QString AboutViewModel::settingsLabel() const
{
    return QStringLiteral("About");
}

QString AboutViewModel::versionLine() const
{
    QString ver = QCoreApplication::applicationVersion().trimmed();
#ifdef TP_APP_VERSION
    if (ver.isEmpty())
        ver = QString::fromUtf8(TP_APP_VERSION);
#endif
    if (ver.isEmpty())
        ver = QStringLiteral("0.0.0");
    return QStringLiteral("Version ") + ver;
}
