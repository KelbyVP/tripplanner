// Qt Quick Test entry for Feature and Client binaries. App keeps its own
// main that loads bundled fonts; those fonts live in app, so this file
// must not include Fonts.h.
#include "TpNoModalDialogs.h"

#include <QtQuickTest>
#include <QCoreApplication>
#include <QSettings>

class TpQmlSetup : public QObject
{
    Q_OBJECT

public slots:
    void applicationAvailable()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTest"));
        QCoreApplication::setApplicationName(QStringLiteral("QmlTest"));
        QSettings().clear();
    }
};

QUICK_TEST_MAIN_WITH_SETUP(tp_qml, TpQmlSetup)

#include "tst_qml_main.moc"
