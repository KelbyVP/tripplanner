#include "AppServices.h"
#include "LaunchOptions.h"
#include "platform/WinFolderDialog.h"
#include "SessionInstall.h"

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
#include "LayoutService.h"
#include "ProductionEndpoints.h"
#include "ScreenModelFetcher.h"
#include "StartupClock.h"
#include "vision-onnx/OrtRuntime.h"
#include "FrameViewModel.h"
#include "OnboardingService.h"
#include "OnboardingViewModel.h"
#include "LeaveByViewModel.h"
#include "PackViewModel.h"
#include "prepare/PrepareViewModel.h"
#include "intown/InTownViewModel.h"
#include "memories/MemoriesViewModel.h"
#include "PortsViewModel.h"
#include "SettingsModel.h"
#include "SkinController.h"
#include "TodayViewModel.h"
#include "capture/AndroidLibraryScanner.h"
#include "capture/FolderLibraryScanner.h"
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
#include "screening/FaceIndexScreenOracle.h"
#include "screening/ScreeningService.h"
#include "screening/ScreeningViewModel.h"
#include "screening/Tier0Screen.h"
#include "platform/ISleepCounters.h"
#include "platform/NotificationPermission.h"
#include "speech/SpeechController.h"
#include "TravelItemEditor.h"
#include "TravelItemViewModel.h"
#include "TripGateViewModel.h"
#include "UpdateViewModel.h"

#include <QDateTime>
#include <QFile>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>
#include "AppPaths.h"
#include <QThreadPool>
#include <QTimer>

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <utility>

#ifdef Q_OS_ANDROID
#include "capture/AndroidPhotoPicker.h"
#endif

namespace {

struct LateGate {
    std::mutex mutex;
    std::condition_variable cv;
    std::atomic<bool> stopping{false};
    bool taskInFlight = false;

    void stopAndWait()
    {
        std::unique_lock<std::mutex> lock(mutex);
        stopping.store(true, std::memory_order_release);
        cv.wait(lock, [this] { return !taskInFlight; });
    }
};

} // namespace

struct AppServices::Late {
    std::shared_ptr<LateGate> gate = std::make_shared<LateGate>();
    std::unique_ptr<SleepProbe> sleepProbe;
    std::unique_ptr<QtScreenMedia> screenMedia;
#ifdef Q_OS_ANDROID
    std::unique_ptr<AndroidPhotoPicker> androidPicker;
#else
    std::unique_ptr<FolderPhotoPicker> folderPicker;
#endif
    std::unique_ptr<OnnxFaceBackend> onnx;
    std::unique_ptr<FaceIndex> faces;
    std::unique_ptr<FaceIndexScreenOracle> faceOracle;
    std::unique_ptr<OcecEyeBackend> ocec;
    std::unique_ptr<EyeState> eye;
    std::unique_ptr<OnnxScreenBackend> screenBackend;
    std::unique_ptr<Tier0Screen> tier0;
    std::unique_ptr<ScreeningService> screening;
    std::unique_ptr<ScreenModelFetcher> screenModelFetcher;
    std::unique_ptr<LibraryScanner> libraryScanner;

    void resetServices()
    {
        if (screenModelFetcher)
            screenModelFetcher->cancel();
        screenModelFetcher.reset();
        libraryScanner.reset();
        screening.reset();
        tier0.reset();
        if (screenBackend)
            screenBackend->setFaceOracle(nullptr);
        screenBackend.reset();
        faceOracle.reset();
        eye.reset();
        ocec.reset();
        faces.reset();
        onnx.reset();
#ifdef Q_OS_ANDROID
        androidPicker.reset();
#else
        folderPicker.reset();
#endif
        screenMedia.reset();
        sleepProbe.reset();
    }
};

AppServices::AppServices()
    : m_late(std::make_unique<Late>())
{
}

AppServices::~AppServices()
{
    if (m_late && m_late->gate)
        m_late->gate->stopAndWait();
}

int AppServices::run(int argc, char *argv[])
{
    StartupClock::instance().start();
    StartupClock::instance().mark(QStringLiteral("main_start"));

    if (m_late->gate)
        m_late->gate->stopAndWait();
    m_late->gate = std::make_shared<LateGate>();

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

    if (const QScreen *primary = QGuiApplication::primaryScreen()) {
        const qreal dpiScale = primary->logicalDotsPerInch() / 96.0;
        if (dpiScale > 1.01)
            LayoutService::instance()->setTextScale(dpiScale);
    }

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

    struct RunCleanup {
        Late *late;
        std::function<void()> join;
        ~RunCleanup()
        {
            if (late && late->gate)
                late->gate->stopAndWait();
            if (join)
                join();
            auto *cap = CaptureController::instance();
            cap->setProductionMedia(nullptr);
            cap->setSpeech(nullptr);
            cap->setLocationSource(nullptr);
            cap->setPicker(nullptr);
            cap->setFaceIndex(nullptr);
            cap->setEye(nullptr);
            cap->setScanner(nullptr);
            LeaveByViewModel::setProductionLocation(nullptr);
            ScreeningViewModel::setProductionParts(nullptr, nullptr);
            MemoriesViewModel::setProductionScreening(nullptr);
            ContestedSheetModel::install(nullptr);
            if (late)
                late->resetServices();
        }
    } runCleanup{m_late.get(), joinProbe};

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
                         if (state == Qt::ApplicationActive && m_late->sleepProbe)
                             m_late->sleepProbe->sample(systemClock().utcNow().toMSecsSinceEpoch());
                     });

    // Brief 19 PR 6, K9. The decoding source. The read-only source PR 5 shipped
    // holds every clip back for want of a frame, which was honest while nothing
    // in the tree decoded video and is not the product now that something does.
    // Its class is deliberately not named here: tst_qt_capture_sources pins this
    // choice with a plain string search, the way tst_models pins the backend.
    m_late->screenMedia = std::make_unique<QtScreenMedia>();
#ifdef Q_OS_ANDROID
    m_late->androidPicker = std::make_unique<AndroidPhotoPicker>();
    CaptureController::instance()->setPicker(m_late->androidPicker.get());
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

    InTownViewModel::instance()->setAllowGenericFallback(true);
    if (OnboardingService *onboardSvc = OnboardingService::instance()) {
        const QString uid = onboardSvc->userId().trimmed();
        if (!uid.isEmpty())
            InTownViewModel::instance()->setCurrentTraveler(uid);
    }
    QObject::connect(onboarding, &OnboardingViewModel::registrationSucceeded, &app, []() {
        if (OnboardingService *svc = OnboardingService::instance()) {
            const QString uid = svc->userId().trimmed();
            if (!uid.isEmpty())
                InTownViewModel::instance()->setCurrentTraveler(uid);
        }
    });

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
                    if (OnboardingViewModel::instance()->isOnboarded())
                        NotificationPermission::ensureNotificationPermission();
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
    const std::shared_ptr<LateGate> gate = m_late->gate;
    QTimer::singleShot(0, &app, [this, gate]() {
        {
            std::lock_guard<std::mutex> lock(gate->mutex);
            if (gate->stopping.load(std::memory_order_acquire))
                return;
            gate->taskInFlight = true;
        }
        QThreadPool::globalInstance()->start([this, gate]() {
            struct FlightGuard {
                std::shared_ptr<LateGate> g;
                ~FlightGuard()
                {
                    std::lock_guard<std::mutex> lock(g->mutex);
                    g->taskInFlight = false;
                    g->cv.notify_all();
                }
            } flight{gate};
            if (gate->stopping.load(std::memory_order_acquire))
                return;
            const QString appData = AppPaths::appData();
            QString faceScope = QStringLiteral("personal");
            if (OnboardingService *onboardSvc = OnboardingService::instance()) {
                const QString uid = onboardSvc->userId().trimmed();
                if (!uid.isEmpty())
                    faceScope = uid;
            }
            auto onnx = std::make_unique<OnnxFaceBackend>();
            if (gate->stopping.load(std::memory_order_acquire))
                return;
            auto faces = std::make_unique<FaceIndex>(appData, faceScope);
            auto ocec = std::make_unique<OcecEyeBackend>();
            auto eye = std::make_unique<EyeState>();
            if (gate->stopping.load(std::memory_order_acquire))
                return;
            // Brief 19, the screening composition root.
            auto screenBackend =
                std::make_unique<OnnxScreenBackend>(appData + QStringLiteral("/models"));
            if (!screenBackend->ready()) {
                qInfo("Screening unavailable: %s",
                      qUtf8Printable(screenBackend->refuseReason()));
            }
            auto tier0 = std::make_unique<Tier0Screen>();
            auto screening = std::make_unique<ScreeningService>(*screenBackend);
            {
                std::lock_guard<std::mutex> lock(gate->mutex);
                if (gate->stopping.load(std::memory_order_acquire))
                    return;
                m_late->onnx = std::move(onnx);
                m_late->faces = std::move(faces);
                m_late->ocec = std::move(ocec);
                m_late->eye = std::move(eye);
                m_late->screenBackend = std::move(screenBackend);
                m_late->tier0 = std::move(tier0);
                m_late->screening = std::move(screening);
            }
            QCoreApplication *coreApp = QCoreApplication::instance();
            if (!coreApp)
                return;
            QMetaObject::invokeMethod(coreApp, [this, gate]() {
                std::lock_guard<std::mutex> lock(gate->mutex);
                if (gate->stopping.load(std::memory_order_acquire) || !m_late->faces
                    || !m_late->onnx || !m_late->eye || !m_late->ocec || !m_late->tier0
                    || !m_late->screening)
                    return;
                m_late->faces->setDetector(m_late->onnx.get());
                m_late->faces->setEmbedder(m_late->onnx.get());
                CaptureController::instance()->setFaceIndex(m_late->faces.get());
                m_late->faceOracle = std::make_unique<FaceIndexScreenOracle>(m_late->faces.get());
                m_late->screenBackend->setFaceOracle(m_late->faceOracle.get());
                m_late->eye->setDetector(m_late->onnx.get());
                m_late->eye->setClassifier(m_late->ocec.get());
                CaptureController::instance()->setEye(m_late->eye.get());
                m_late->tier0->setEyeState(m_late->eye.get());
                m_late->screening->setTier0(m_late->tier0.get());
#ifdef Q_OS_ANDROID
                m_late->libraryScanner = std::make_unique<AndroidLibraryScanner>();
#else
                auto folderScanner = std::make_unique<FolderLibraryScanner>();
                const QString picturesDir =
                    QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
                if (!picturesDir.isEmpty())
                    folderScanner->setFolder(picturesDir);
                m_late->libraryScanner = std::move(folderScanner);
#endif
                CaptureController::instance()->setScanner(m_late->libraryScanner.get());
                ScreeningViewModel::setProductionParts(m_late->screening.get(),
                                                       m_late->screenMedia.get());
                MemoriesViewModel::setProductionScreening(m_late->screening.get());
                if (!m_late->screenBackend->ready()) {
                    m_late->screenModelFetcher = std::make_unique<ScreenModelFetcher>();
                    m_late->screenModelFetcher->setAppDataDir(AppPaths::appData());
                    m_late->screenModelFetcher->setModelUrl(
                        QUrl(QString::fromLatin1(kDefaultScreenModelUrl)));
                    m_late->screenModelFetcher->setExpectedSha256(
                        QString::fromLatin1(kDefaultScreenModelSha256));
                    QObject::connect(
                        m_late->screenModelFetcher.get(), &ScreenModelFetcher::modelReady,
                        m_late->screenModelFetcher.get(), [this](const QString &) {
                            if (!m_late || !m_late->screening)
                                return;
                            ScreeningViewModel::setProductionParts(nullptr, nullptr);
                            ScreeningViewModel::setProductionParts(m_late->screening.get(),
                                                                   m_late->screenMedia.get());
                            MemoriesViewModel::setProductionScreening(nullptr);
                            MemoriesViewModel::setProductionScreening(m_late->screening.get());
                        });
                    if (OnboardingViewModel::instance()->isOnboarded())
                        m_late->screenModelFetcher->ensureModel();
                    QObject::connect(
                        OnboardingViewModel::instance(),
                        &OnboardingViewModel::registrationSucceeded,
                        m_late->screenModelFetcher.get(), [this]() {
                            if (m_late && m_late->screenModelFetcher)
                                m_late->screenModelFetcher->ensureModel();
                        });
                }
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
