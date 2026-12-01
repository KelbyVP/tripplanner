#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QCoreApplication>

#include "ArtworkSession.h"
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
#include "TravelItemViewModel.h"
#include "TripGateViewModel.h"
#include "UpdateViewModel.h"

#include <QDateTime>
#include <QFile>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QThreadPool>
#include <QTimer>

#ifdef Q_OS_ANDROID
#include "capture/AndroidPhotoPicker.h"
#endif

#ifdef Q_OS_WIN
#include <shlobj.h>
#include <shobjidl.h>
#endif

namespace {

QString nativeWinFolderPick()
{
#ifdef Q_OS_WIN
    IFileOpenDialog *dlg = nullptr;
    const HRESULT created = CoCreateInstance(CLSID_FileOpenDialog, nullptr,
                                             CLSCTX_INPROC_SERVER,
                                             IID_PPV_ARGS(&dlg));
    if (FAILED(created) || !dlg)
        return {};
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    QString folder;
    if (SUCCEEDED(dlg->Show(nullptr))) {
        IShellItem *item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                folder = QString::fromWCharArray(path);
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dlg->Release();
    return folder;
#else
    return {};
#endif
}

} // namespace

int main(int argc, char *argv[])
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
    const QString appData =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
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
    static SleepProbe sleepProbe(appData + QStringLiteral("/clocks"),
                                 osSleepCounters(), *platformServices());
    sleepProbe.sample(systemClock().utcNow().toMSecsSinceEpoch());
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &app,
                     [](Qt::ApplicationState state) {
                         if (state == Qt::ApplicationActive)
                             sleepProbe.sample(systemClock().utcNow().toMSecsSinceEpoch());
                     });

    // Brief 19 PR 6, K9. The decoding source. The read-only source PR 5 shipped
    // holds every clip back for want of a frame, which was honest while nothing
    // in the tree decoded video and is not the product now that something does.
    // Its class is deliberately not named here: tst_qt_capture_sources pins this
    // choice with a plain string search, the way tst_models pins the backend.
    static QtScreenMedia screenMedia;
#ifdef Q_OS_ANDROID
    static AndroidPhotoPicker androidPicker;
    CaptureController::instance()->setPicker(&androidPicker);
#else
    static FolderPhotoPicker folderPicker;
    folderPicker.setSelectFolder(&nativeWinFolderPick);
    CaptureController::instance()->setPicker(&folderPicker);
#endif

    // Brief 14 K26. Both singletons offer themselves to the same cross-attach,
    // so whichever QML builds first, one session and one repository serve both.
    TodayViewModel::setCreateAttach(&ArtworkSession::attachTo);
    LeaveByViewModel::setCreateAttach(&ArtworkSession::attachTo);
    PortsViewModel::setCreateAttach(&ArtworkSession::attachTo);
    PackViewModel::setCreateAttach(&ArtworkSession::attachTo);
    PrepareViewModel::setCreateAttach(&ArtworkSession::attachTo);
    MemoriesViewModel::setCreateAttach(&ArtworkSession::attachTo);
    FrameViewModel::setCreateAttach(&ArtworkSession::attachTo);
    ScreeningViewModel::setCreateAttach(&ArtworkSession::attachTo);

    OnboardingViewModel *onboarding = OnboardingViewModel::instance();
    qmlRegisterSingletonInstance("TripPlanner", 1, 0, "Onboarding", onboarding);
    qmlRegisterSingletonInstance("TripPlanner.Skin", 1, 0, "Onboarding", onboarding);
    qmlRegisterSingletonType<TripGateViewModel>("TripPlanner", 1, 0, "TripGate", &TripGateViewModel::create);
    qmlRegisterSingletonType<TripGateViewModel>("TripPlanner.Skin", 1, 0, "TripGate", &TripGateViewModel::create);
    qmlRegisterSingletonType<TravelItemViewModel>("TripPlanner.Travel", 1, 0, "Travel", &TravelItemViewModel::create);
    qmlRegisterSingletonType<TravelItemViewModel>("TripPlanner", 1, 0, "Travel", &TravelItemViewModel::create);
    qmlRegisterSingletonType<TravelItemViewModel>("TripPlanner.Skin", 1, 0, "Travel", &TravelItemViewModel::create);
    qmlRegisterSingletonType<UpdateViewModel>("TripPlanner.Update", 1, 0, "Update", &UpdateViewModel::create);
    qmlRegisterSingletonType<UpdateViewModel>("TripPlanner", 1, 0, "Update", &UpdateViewModel::create);
    qmlRegisterSingletonType<UpdateViewModel>("TripPlanner.Skin", 1, 0, "Update", &UpdateViewModel::create);

    onboarding->processHeadlessBootstrap();

    const QStringList args = app.arguments();

    // Gate-only: load the QML module (the ABI-sensitive import) and exit.
    if (args.contains(QStringLiteral("--smoke"))) {
        QQmlApplicationEngine engine;
        installBlockedQmlNetwork(&engine);
        engine.setInitialProperties({{QStringLiteral("initialPage"), QStringLiteral("today")}});
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/TripPlanner/qml/main.qml")));
        joinProbe();
        return engine.rootObjects().isEmpty() ? 1 : 0;
    }

    QString initialPage = DestinationModel::lastDestination();
    const int pageIndex = args.indexOf(QStringLiteral("--page"));
    if (pageIndex >= 0 && pageIndex + 1 < args.size()) {
        initialPage = args.at(pageIndex + 1);
        if (!DestinationCatalogue::hasPage(initialPage)) {
            qWarning("%s", qPrintable(DestinationCatalogue::unknownPageMessage(initialPage)));
            joinProbe();
            return 2;
        }
    } else if (!DestinationCatalogue::hasPage(initialPage)) {
        initialPage = QStringLiteral("today");
    }

    SkinController::setLookLock(args.contains(QStringLiteral("--look-lock")));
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
    QTimer::singleShot(0, &app, []() {
        QThreadPool::globalInstance()->start([]() {
            const QString appData =
                QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            static OnnxFaceBackend onnx;
            static FaceIndex faces(appData, QStringLiteral("personal"));
            static OcecEyeBackend ocec;
            static EyeState eye;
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
            static OnnxScreenBackend screenBackend;
            if (!screenBackend.ready()) {
                qInfo("Screening unavailable: %s",
                      qUtf8Printable(screenBackend.refuseReason()));
            }
            static Tier0Screen tier0;
            static ScreeningService screening(screenBackend);
            // The eye is the one built above for the capture path, passed by
            // pointer. A second OcecEyeBackend would load the same model twice
            // and let the two halves of the app disagree about the same frame.
            QMetaObject::invokeMethod(QCoreApplication::instance(), []() {
                faces.setDetector(&onnx);
                faces.setEmbedder(&onnx);
                CaptureController::instance()->setFaceIndex(&faces);
                eye.setDetector(&onnx);
                eye.setClassifier(&ocec);
                CaptureController::instance()->setEye(&eye);
                tier0.setEyeState(&eye);
                static AndroidLibraryScanner libraryScanner;
                CaptureController::instance()->setScanner(&libraryScanner);
                ScreeningViewModel::setProductionParts(&screening, &screenMedia);
                // Brief 19 PR 6, K4. The share control and the gallery it opens
                // read the same service. Two services would let the control
                // claim a readiness the page then contradicts.
                MemoriesViewModel::setProductionScreening(&screening);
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
