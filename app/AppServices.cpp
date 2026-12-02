#include "AppServices.h"
#include "LaunchOptions.h"
#include "platform/WinFolderDialog.h"
#include "ui/SessionInstall.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QCoreApplication>

#include "ArtworkSession.h"
#include "conflict/ContestedSheetModel.h"
#include "DestinationCatalogue.h"
#include "DestinationModel.h"
#include "BlockedQmlNetwork.h"
#include "FaceProbe.h"
#include "FixtureTrip.h"
#include "Fonts.h"
#include "StartupClock.h"
#include "vision-onnx/OrtRuntime.h"
#include "FrameViewModel.h"
#include "OnboardingViewModel.h"
#include "LeaveByViewModel.h"
#include "PackViewModel.h"
#include "prepare/PrepareViewModel.h"
#include "memories/MemoriesViewModel.h"
#include "PortsViewModel.h"
#include "SettingsModel.h"
#include "SkinController.h"
#include "TodayViewModel.h"
#include "capture/AndroidLibraryScanner.h"
#include "capture/CaptureController.h"
#include "faces/EyeState.h"
#include "capture/FolderPhotoPicker.h"
#include "vision-onnx/OcecEyeBackend.h"
#include "capture/QtLocationSource.h"
#include "IClock.h"
#include "capture/SleepProbe.h"
#include "capture-qt/QtMediaSource.h"
#include "capture-qt/QtScreenMedia.h"
#include "faces/FaceIndex.h"
#include "vision-onnx/OnnxFaceBackend.h"
#include "vision-onnx/OnnxScreenBackend.h"
#include "screening/ScreeningService.h"
#include "screening/ScreeningViewModel.h"
#include "screening/Tier0Screen.h"
#include "platform/ISleepCounters.h"
#include "speech/SpeechController.h"
#include "TravelItemEditor.h"
#include "TravelItemViewModel.h"
#include "TripGateViewModel.h"
#include "UpdateViewModel.h"

#include <QDateTime>
#include <QFile>
#include <QQuickWindow>
#include "AppPaths.h"
#include <QThreadPool>
#include <QTimer>

#ifdef Q_OS_ANDROID
#include "capture/AndroidPhotoPicker.h"
#endif

struct AppServices::Late {
    std::unique_ptr<SleepProbe> sleepProbe;
    std::unique_ptr<QtScreenMedia> screenMedia;
    std::unique_ptr<FolderPhotoPicker> folderPicker;
    std::unique_ptr<OnnxFaceBackend> onnx;
    std::unique_ptr<FaceIndex> faces;
    std::unique_ptr<OcecEyeBackend> ocec;
    std::unique_ptr<EyeState> eye;
    std::unique_ptr<OnnxScreenBackend> screenBackend;
    std::unique_ptr<Tier0Screen> tier0;
    std::unique_ptr<ScreeningService> screening;
    std::unique_ptr<AndroidLibraryScanner> libraryScanner;
};

AppServices::AppServices()
    : m_late(std::make_unique<Late>())
{
}

AppServices::~AppServices() = default;

int AppServices::run(int argc, char *argv[])
{
    StartupClock::instance().start();
    StartupClock::instance().mark(QStringLiteral("main_start"));

    // Prefer Basic on Android. build-android.ps1 drops the other Controls
    // styles and Qt Test from libs.xml and from libs/ before gradle. Deleting
    // a .so while leaving its name in that list is a hard fatal (0.6.10).
#ifdef Q_OS_ANDROID
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
#endif

    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("TripPlanner"));
    app.setApplicationName(QStringLiteral("Are We There Yet"));
#ifndef TP_APP_VERSION
#error TP_APP_VERSION is the one installed-version stamp
#endif
    app.setApplicationVersion(QLatin1String(TP_APP_VERSION));

    qRegisterMetaType<ParsedTripPayload>("ParsedTripPayload");

#ifdef Q_OS_ANDROID
    auto *probeWorker = new FaceProbeWorker(&app);
    QObject::connect(probeWorker, &FaceProbeWorker::probeFinished, &app, [](bool ok, const QString &reason) {
        if (!ok) {
            qWarning("[FaceProbe] Hardware gate verification failed: %s", qUtf8Printable(reason));
        } else {
            qInfo("[FaceProbe] Hardware gate passed.");
        }
    }, Qt::QueuedConnection);
#else
    FaceProbeWorker *probeWorker = nullptr;
#endif

    auto joinProbe = [&probeWorker]() {
#ifdef Q_OS_ANDROID
        if (probeWorker && probeWorker->isRunning()) {
            probeWorker->requestInterruption();
            probeWorker->wait(3000);
        }
#endif
    };

    QStringList failedFonts;
    if (!loadSplashFont(&failedFonts)) {
        for (const QString &path : failedFonts)
            qWarning("Splash font load failed: %s", qUtf8Printable(path));
    }
    loadRemainingFontsAsync();
    StartupClock::instance().mark(QStringLiteral("splash_font"));

    QtMediaSource productionMedia;
    CaptureController::instance()->setProductionMedia(&productionMedia);
    SpeechController speech;
    CaptureController::instance()->setSpeech(&speech);
    QtLocationSource productionLocation;
    CaptureController::instance()->setLocationSource(&productionLocation);
    LeaveByViewModel::setProductionLocation(&productionLocation);
    AppPaths::resolve();
    const QString appData = AppPaths::appData();
    // Brief 15 W4 (K-7). The measurement the ladder was waiting for, taken by
    // the app rather than by a person with a laptop that has slept.
    //
    // Both interrupt-time counters, read now and read again every time the app
    // comes to the front; their difference is how long this machine has slept
    // since it booted, and clockJumpRungsAvailable() answers from the record.
    // Sampling on activation rather than on a native power event is deliberate:
    // the difference is cumulative since boot, so a sample taken minutes - or
    // launches - after a suspend reads the same number, and a WM_POWERBROADCAST
    // filter would add a platform seam that buys nothing.
    //
    // Until this machine sleeps the record shows nought, R1, R2 and R5 stay
    // off, and the ladder answers R3, R4 and R6 exactly as it does today.
    m_late->sleepProbe = std::make_unique<SleepProbe>(appData + QStringLiteral("/clocks"),
                                                       osSleepCounters(), *platformServices());
    m_late->sleepProbe->sample(systemClock().utcNow().toMSecsSinceEpoch());
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &app,
                     [this](Qt::ApplicationState state) {
                         if (state == Qt::ApplicationActive)
                             m_late->sleepProbe->sample(systemClock().utcNow().toMSecsSinceEpoch());
                     });

    // Brief 19 PR 6, K9. The decoding source. The read-only source PR 5 shipped
    // holds every clip back for want of a frame, which was honest while nothing
    // in the tree decoded video and is not the product now that something does.
    // Its class is deliberately not named here: tst_qt_capture_sources pins this
    // choice with a plain string search, the way tst_models pins the backend.
    m_late->screenMedia = std::make_unique<QtScreenMedia>();
#ifdef Q_OS_ANDROID
    auto *androidPicker = new AndroidPhotoPicker(&app);
    CaptureController::instance()->setPicker(androidPicker);
#else
    m_late->folderPicker = std::make_unique<FolderPhotoPicker>();
    m_late->folderPicker->setSelectFolder(&nativeWinFolderPick);
    CaptureController::instance()->setPicker(m_late->folderPicker.get());
#endif

    // Brief 14 K26. Both singletons offer themselves to the same cross-attach,
    // so whichever QML builds first, one session and one repository serve both.
    SessionInstall::arm(&ServerSession::attachInstalled);

    OnboardingViewModel *onboarding = OnboardingViewModel::instance();
    qmlRegisterSingletonInstance("TripPlanner", 1, 0, "Onboarding", onboarding);
    qmlRegisterSingletonInstance("TripPlanner.Skin", 1, 0, "Onboarding", onboarding);
    // The session's WriteQueue does not exist until configureFromEnvironment.
    // SyncWiring::bind attaches it with setWriteQueue. This is the one model.
    auto *contestedSheet = new ContestedSheetModel(&app);
    QQmlEngine::setObjectOwnership(contestedSheet, QQmlEngine::CppOwnership);
    ContestedSheetModel::install(contestedSheet);
    qmlRegisterSingletonInstance("TripPlanner.Skin", 1, 0, "Contested", contestedSheet);
    qmlRegisterSingletonType<TripGateViewModel>("TripPlanner", 1, 0, "TripGate", &TripGateViewModel::create);
    qmlRegisterSingletonType<TripGateViewModel>("TripPlanner.Skin", 1, 0, "TripGate", &TripGateViewModel::create);
    qmlRegisterUncreatableType<TravelItemEditor>("TripPlanner.Travel", 1, 0, "TravelItemEditor",
                                             "Travel owns the editor");
    qmlRegisterUncreatableType<TravelItemEditor>("TripPlanner", 1, 0, "TravelItemEditor",
                                             "Travel owns the editor");
    qmlRegisterUncreatableType<TravelItemEditor>("TripPlanner.Skin", 1, 0, "TravelItemEditor",
                                             "Travel owns the editor");
    qmlRegisterUncreatableType<TravelItemForm>("TripPlanner.Travel", 1, 0, "TravelItemForm",
                                             "Travel owns the form");
    qmlRegisterUncreatableType<TravelItemForm>("TripPlanner", 1, 0, "TravelItemForm",
                                             "Travel owns the form");
    qmlRegisterUncreatableType<TravelItemForm>("TripPlanner.Skin", 1, 0, "TravelItemForm",
                                             "Travel owns the form");
    qmlRegisterSingletonType<TravelItemViewModel>("TripPlanner.Travel", 1, 0, "Travel", &TravelItemViewModel::create);
    qmlRegisterSingletonType<TravelItemViewModel>("TripPlanner", 1, 0, "Travel", &TravelItemViewModel::create);
    qmlRegisterSingletonType<TravelItemViewModel>("TripPlanner.Skin", 1, 0, "Travel", &TravelItemViewModel::create);
    qmlRegisterSingletonType<UpdateViewModel>("TripPlanner.Update", 1, 0, "Update", &UpdateViewModel::create);
    qmlRegisterSingletonType<UpdateViewModel>("TripPlanner", 1, 0, "Update", &UpdateViewModel::create);
    qmlRegisterSingletonType<UpdateViewModel>("TripPlanner.Skin", 1, 0, "Update", &UpdateViewModel::create);

    onboarding->processHeadlessBootstrap();

    const LaunchOptions options = LaunchOptions::parse(app.arguments());
    if (!options.demoState.isEmpty())
        LeaveByViewModel::armDemoState(options.demoState);
    if (options.hasDemoOffset)
        LeaveByViewModel::armDemoOffset(options.demoOffsetMinutes);
    SettingsModel::setLeaveByDemoHook(&LeaveByViewModel::onSettingsDemoPreview);

    // Gate-only: load the QML module (the ABI-sensitive import) and exit.
    if (options.smoke) {
        QQmlApplicationEngine engine;
        installBlockedQmlNetwork(&engine);
        engine.setInitialProperties({{QStringLiteral("initialPage"), QStringLiteral("today")}});
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/TripPlanner/qml/main.qml")));
        joinProbe();
        return engine.rootObjects().isEmpty() ? 1 : 0;
    }

    QString initialPage = DestinationModel::lastDestination();
    if (!options.page.isEmpty()) {
        initialPage = options.page;
        if (!DestinationCatalogue::hasPage(initialPage)) {
            qWarning("%s", qPrintable(DestinationCatalogue::unknownPageMessage(initialPage)));
            joinProbe();
            return 2;
        }
    } else if (!DestinationCatalogue::hasPage(initialPage)) {
        initialPage = QStringLiteral("today");
    }

    SkinController::setLookLock(options.lookLock);
    if (SkinController::lookLock()) {
        loadBundledFonts();
        if (!journalFamiliesPresent()) {
            qWarning("Look-lock requires Source Serif 4, Inter, and Dancing Script");
            joinProbe();
            return 1;
        }
    }

    QQmlApplicationEngine engine;
    installBlockedQmlNetwork(&engine);
    engine.setInitialProperties({{QStringLiteral("initialPage"), initialPage}});

    const QString fullJourney = QStringLiteral(":/qt/qml/TripPlanner/fixtures/escape_full_journey.json");
    if (QFile::exists(fullJourney)) {
        FixtureTrip::instance()->loadAsync(fullJourney);
    }

    const QUrl url(QStringLiteral("qrc:/qt/qml/TripPlanner/qml/main.qml"));
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, [&joinProbe]() {
            joinProbe();
            QCoreApplication::exit(-1);
        },
        Qt::QueuedConnection);
    StartupClock::instance().mark(QStringLiteral("before_engine"));
    CaptureController::deferStartupScan();
    engine.load(url);
    StartupClock::instance().mark(QStringLiteral("engine_loaded"));
    QQuickWindow *startupWindow = nullptr;
    if (!engine.rootObjects().isEmpty())
        startupWindow = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (startupWindow) {
        QObject::connect(
            startupWindow, &QQuickWindow::frameSwapped, startupWindow,
            [probeWorker, startupWindow]() {
                StartupClock::instance().markFirstFrame();
                QTimer::singleShot(0, startupWindow, [probeWorker]() {
                    CaptureController::releaseStartupScan();
                    ArtworkSession::releaseAfterFirstFrame();
#ifdef Q_OS_ANDROID
                    if (probeWorker && !probeWorker->isRunning())
                        probeWorker->start();
#else
                    Q_UNUSED(probeWorker);
#endif
                });
            },
            static_cast<Qt::ConnectionType>(Qt::QueuedConnection | Qt::SingleShotConnection));
    } else {
        StartupClock::instance().markFirstFrame();
        CaptureController::releaseStartupScan();
        ArtworkSession::releaseAfterFirstFrame();
#ifdef Q_OS_ANDROID
        if (probeWorker && !probeWorker->isRunning())
            probeWorker->start();
#endif
    }

    // 0.6.28 cold start. The ONNX face backend, the screening backend, the eye
    // backend, FaceIndex, and the library scan used to be constructed (or
    // run) here in main(), ahead of the window: every ONNX model load and
    // MediaStore query sat on the start path ahead of the first frame. The
    // window now comes up first. One queued hop after it is shown hands the
    // heavy construction to a pool thread, and the finished objects are wired
    // on the GUI thread. Nothing before the engine.load above may construct
    // any of them; the pool lambda owns them from then on.
    QTimer::singleShot(0, &app, [this]() {
        QThreadPool::globalInstance()->start([this]() {
            const QString appData = AppPaths::appData();
            m_late->onnx = std::make_unique<OnnxFaceBackend>();
            m_late->faces = std::make_unique<FaceIndex>(appData, QStringLiteral("personal"));
            m_late->ocec = std::make_unique<OcecEyeBackend>();
            m_late->eye = std::make_unique<EyeState>();
            // Brief 19, the screening composition root.
            //
            // On a clean clone with no ONNX Runtime and no weights,
            // OnnxScreenBackend reports ready() == false and CannotClassify
            // for every still - so `Proposed` stays empty and share stays
            // unavailable (K3, K7). A build carrying both starts screening
            // with no further edit to this file.
            //
            // No face oracle is installed. K8's OtherChildren rule is an AND
            // with the face index, and with no oracle the category fires on
            // the image alone, which is the fail-closed half of that AND. An
            // oracle built on a face stack that cannot run here would answer
            // "no unmatched face" for every still and quietly switch the
            // category off, which is the one direction this brief must never
            // drift in - see IScreenFaceOracle.h.
            m_late->screenBackend = std::make_unique<OnnxScreenBackend>();
            if (!m_late->screenBackend->ready()) {
                qInfo("Screening unavailable: %s",
                      qUtf8Printable(m_late->screenBackend->refuseReason()));
            }
            m_late->tier0 = std::make_unique<Tier0Screen>();
            m_late->screening = std::make_unique<ScreeningService>(*m_late->screenBackend);
            // The eye is the one built above for the capture path, passed by
            // pointer. A second OcecEyeBackend would load the same model twice
            // and let the two halves of the app disagree about the same frame.
            QMetaObject::invokeMethod(QCoreApplication::instance(), [this]() {
                m_late->faces->setDetector(m_late->onnx.get());
                m_late->faces->setEmbedder(m_late->onnx.get());
                CaptureController::instance()->setFaceIndex(m_late->faces.get());
                m_late->eye->setDetector(m_late->onnx.get());
                m_late->eye->setClassifier(m_late->ocec.get());
                CaptureController::instance()->setEye(m_late->eye.get());
                m_late->tier0->setEyeState(m_late->eye.get());
                m_late->libraryScanner = std::make_unique<AndroidLibraryScanner>();
                CaptureController::instance()->setScanner(m_late->libraryScanner.get());
                ScreeningViewModel::setProductionParts(m_late->screening.get(),
                                                       m_late->screenMedia.get());
                // Brief 19 PR 6, K4. The share control and the gallery it opens
                // read the same service. Two services would let the control
                // claim a readiness the page then contradicts.
                MemoriesViewModel::setProductionScreening(m_late->screening.get());
            }, Qt::QueuedConnection);
        });
    });

    // Step 2: leaving the app stops a live take. The guarded stop finalizes
    // a recording voice take and is a no-op otherwise.
    QObject::connect(&app, &QGuiApplication::aboutToQuit, [] {
        CaptureController::instance()->stopVoice();
    });

    const int rc = app.exec();
    joinProbe();
    return rc;
}
