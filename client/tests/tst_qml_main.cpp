// Qt Quick Test entry point. Runs every tst_*.qml under tests/qml.
//
// The ViewModels, the fixture and the skin register themselves as QML
// singletons, so the engine builds them and this file installs nothing. It
// only points QSettings at a test name, because a QML test changes the skin
// and SkinController persists that choice.
#include "TpNoModalDialogs.h"
#include "Fonts.h"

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
        loadBundledFonts();
    }
};

QUICK_TEST_MAIN_WITH_SETUP(tp_qml, TpQmlSetup)

#include "tst_qml_main.moc"
