// Qt Quick Test entry point. Runs every tst_*.qml under tests/qml.
//
// The ViewModels, the fixture and the skin register themselves as QML
// singletons, so the engine builds them. This file points QSettings at a test
// name, because a QML test changes the skin and SkinController persists that
// choice, and it hands the persistent frame the design fixture.
#include "TpNoModalDialogs.h"
#include "SessionInstall.h"
#include "FixtureRepository.h"
#include "Fonts.h"
#include "FrameViewModel.h"
#include "OnboardingViewModel.h"
#include "TravelItemViewModel.h"
#include "TripGateViewModel.h"
#include "UpdateViewModel.h"
#include "conflict/ContestedSheetModel.h"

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
        QSettings settings;
        settings.setValue(QStringLiteral("tp_device_id"), QStringLiteral("dev_test"));
        settings.setValue(QStringLiteral("tp_user_id"), QStringLiteral("usr_test"));
        settings.sync();
        qmlRegisterSingletonInstance("TripPlanner", 1, 0, "Onboarding", OnboardingViewModel::instance());
        qmlRegisterSingletonInstance("TripPlanner.Skin", 1, 0, "Onboarding", OnboardingViewModel::instance());
        static ContestedSheetModel contestedSheet;
        ContestedSheetModel::install(&contestedSheet);
        qmlRegisterSingletonInstance("TripPlanner.Skin", 1, 0, "Contested", &contestedSheet);
        qmlRegisterSingletonType<TripGateViewModel>("TripPlanner", 1, 0, "TripGate", &TripGateViewModel::create);
        qmlRegisterSingletonType<TripGateViewModel>("TripPlanner.Skin", 1, 0, "TripGate", &TripGateViewModel::create);
        qmlRegisterSingletonType<TravelItemViewModel>("TripPlanner.Travel", 1, 0, "Travel", &TravelItemViewModel::create);
        qmlRegisterSingletonType<TravelItemViewModel>("TripPlanner", 1, 0, "Travel", &TravelItemViewModel::create);
        qmlRegisterSingletonType<TravelItemViewModel>("TripPlanner.Skin", 1, 0, "Travel", &TravelItemViewModel::create);
        qmlRegisterSingletonType<UpdateViewModel>("TripPlanner.Update", 1, 0, "Update", &UpdateViewModel::create);
        qmlRegisterSingletonType<UpdateViewModel>("TripPlanner", 1, 0, "Update", &UpdateViewModel::create);
        qmlRegisterSingletonType<UpdateViewModel>("TripPlanner.Skin", 1, 0, "Update", &UpdateViewModel::create);
        loadBundledFonts();
        // The persistent frame names the trip the screens paint. This suite
        // builds no ArtworkSession, so it hands the frame the design fixture
        // directly - the same repository ArtworkSession::attachTo resolves to
        // when there is no session. That production path is driven by
        // tst_session_attach, not from here.
        SessionInstall::arm([](QObject *object) {
            if (auto *frame = qobject_cast<FrameViewModel *>(object))
                frame->setTripRepository(FixtureRepository::instance());
        });
    }
};

QUICK_TEST_MAIN_WITH_SETUP(tp_qml, TpQmlSetup)

#include "tst_qml_main.moc"
