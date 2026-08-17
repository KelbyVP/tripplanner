#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QCoreApplication>
#include <QObject>
#include <QDateTime>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QSysInfo>

#include "AndroidLibraryScanner.h"
#include "AndroidPhotoPicker.h"
#include "CaptureController.h"
#include "CaptureIndex.h"
#include "CaptureSources.h"
#include "EyeState.h"
#include "FolderLibraryScanner.h"
#include "FolderPhotoPicker.h"
#include "Fonts.h"
#include "IPlatformServices.h"
#include "QtMediaSource.h"
#include "SkinController.h"
#include "SpeechController.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <shobjidl.h>
#endif

#ifdef Q_OS_ANDROID
#include <QFile>
#include <QJniObject>
#endif

#ifdef Q_OS_ANDROID
void tpRunFaceProbe();
#endif

namespace {

class SystemClock final : public ClockSource
{
public:
    QDateTime utcNow() const override { return QDateTime::currentDateTimeUtc(); }
    QDateTime wallNow() const override { return QDateTime::currentDateTime(); }
};

class VolumeStorage final : public StorageSource
{
public:
    qint64 freeBytes() const override
    {
        return QStorageInfo(QStandardPaths::writableLocation(
            QStandardPaths::AppDataLocation)).bytesAvailable();
    }
    qint64 usedBytes() const override
    {
        const QStorageInfo vol(QStandardPaths::writableLocation(
            QStandardPaths::AppDataLocation));
        const qint64 total = vol.bytesTotal();
        const qint64 free = vol.bytesAvailable();
        if (total < 0 || free < 0)
            return 0;
        return total - free;
    }
};

class NoFix final : public LocationSource
{
public:
    LocationFix current() const override { return {}; }
};

class AppPlatform final : public IPlatformServices
{
public:
    QString deviceId() const override
    {
        const QByteArray raw = QSysInfo::machineUniqueId();
        if (raw.isEmpty())
            return QStringLiteral("local-device");
        return QString::fromLatin1(raw.toHex());
    }
    bool registerDevice(const QString &) override { return false; }
    NotificationPermission permission() const override
    {
        return NotificationPermission::NotAsked;
    }
    void requestPermission() override {}
    bool scheduleAlarm(AlarmId, QDateTime, QString) override { return false; }
    bool cancelAlarm(AlarmId) override { return false; }
    bool alarmsConfirmed(AlarmId) const override { return false; }
    MicrophonePermission micPermission() const override
    {
        return MicrophonePermission::NotAsked;
    }
    void requestMicPermission() override {}
    Metered metered() const override { return Metered::Unknown; }
    qint64 monotonicElapsedMs() const override
    {
#ifdef Q_OS_ANDROID
        const jlong nanos = QJniObject::callStaticMethod<jlong>(
            "android/os/SystemClock", "elapsedRealtimeNanos", "()J");
        return static_cast<qint64>(nanos / 1000000);
#elif defined(Q_OS_WIN)
        using QueryInterruptTimeFn = void(WINAPI *)(PULONGLONG);
        const auto qit = reinterpret_cast<QueryInterruptTimeFn>(
            GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "QueryInterruptTime"));
        ULONGLONG interruptTime = 0;
        if (qit)
            qit(&interruptTime);
        return static_cast<qint64>(interruptTime / 10000ULL);
#else
        return 0;
#endif
    }
    QString bootId() const override
    {
#ifdef Q_OS_ANDROID
        QFile f(QStringLiteral("/proc/sys/kernel/random/boot_id"));
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            return QStringLiteral("android-boot");
        return QString::fromUtf8(f.readAll().trimmed());
#elif defined(Q_OS_WIN)
        const QByteArray raw = QSysInfo::machineUniqueId();
        const QString machine = raw.isEmpty()
            ? QStringLiteral("local-device")
            : QString::fromLatin1(raw.toHex());
        using NtQueryFn = LONG(WINAPI *)(ULONG, PVOID, ULONG, PULONG);
        const auto ntq = reinterpret_cast<NtQueryFn>(
            GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation"));
        struct TimeOfDayInfo {
            LARGE_INTEGER bootTime;
            LARGE_INTEGER currentTime;
            LARGE_INTEGER timeZoneBias;
            ULONG timeZoneId;
            ULONG reserved;
            ULONGLONG bootTimeBias;
            ULONGLONG sleepTimeBias;
        } info{};
        if (ntq) {
            ULONG retLen = 0;
            if (ntq(3, &info, sizeof(info), &retLen) >= 0) {
                return machine + QLatin1Char('-')
                    + QString::number(static_cast<qulonglong>(info.bootTime.QuadPart), 16);
            }
        }
        return machine;
#else
        return QStringLiteral("unknown-boot");
#endif
    }
};

class AppCapture : public QObject
{
public:
    explicit AppCapture(QObject *parent)
        : QObject(parent)
        , media(this)
        , index(FileCaptureIndex::defaultRoot(), platform)
    {
    }

    QtMediaSource media;
    SystemClock clock;
    NoFix location;
    VolumeStorage storage;
    AppPlatform platform;
    FileCaptureIndex index;
#ifdef Q_OS_ANDROID
    AndroidPhotoPicker picker;
    AndroidLibraryScanner scanner;
#else
    FolderPhotoPicker picker;
    FolderLibraryScanner scanner;
#endif
    SpeechController speech;
    EyeState eyes;
};

#ifndef Q_OS_ANDROID
QString nativeChooseFolder()
{
#ifdef Q_OS_WIN
    IFileDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IFileDialog, reinterpret_cast<void **>(&dlg)))
        || !dlg) {
        return {};
    }
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    QString path;
    if (SUCCEEDED(dlg->Show(nullptr))) {
        IShellItem *item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR wpath = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &wpath)) && wpath) {
                path = QString::fromWCharArray(wpath);
                CoTaskMemFree(wpath);
            }
            item->Release();
        }
    }
    dlg->Release();
    return path;
#else
    return {};
#endif
}
#endif

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("TripPlanner"));
    app.setApplicationName(QStringLiteral("TripPlanner"));
    app.setApplicationVersion(QStringLiteral("0.6.0-brief06"));

#ifdef Q_OS_ANDROID
    tpRunFaceProbe();
#endif

    QStringList failedFonts;
    if (!loadBundledFonts(&failedFonts)) {
        for (const QString &path : failedFonts)
            qWarning("Font load failed: %s", qUtf8Printable(path));
    }

    const QStringList args = app.arguments();

    // Gate-only: load the QML module (the ABI-sensitive import) and exit.
    if (args.contains(QStringLiteral("--smoke"))) {
        QQmlApplicationEngine engine;
        engine.setInitialProperties({{QStringLiteral("initialPage"), QStringLiteral("today")}});
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/TripPlanner/qml/main.qml")));
        return engine.rootObjects().isEmpty() ? 1 : 0;
    }

    QString initialPage = QStringLiteral("today");
    const int pageIndex = args.indexOf(QStringLiteral("--page"));
    if (pageIndex >= 0 && pageIndex + 1 < args.size())
        initialPage = args.at(pageIndex + 1);

    SkinController::setLookLock(args.contains(QStringLiteral("--look-lock")));
    if (SkinController::lookLock() && !journalFamiliesPresent()) {
        qWarning("Look-lock requires Source Serif 4, Inter, and Dancing Script");
        return 1;
    }

    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("initialPage"), initialPage}});

    const QUrl url(QStringLiteral("qrc:/qt/qml/TripPlanner/qml/main.qml"));
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.load(url);

    if (CaptureController *cap = CaptureController::instance()) {
        auto *bundle = new AppCapture(&app);
        cap->setAppDataRoot(
            QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
        cap->setPlatform(&bundle->platform);
        cap->setIndex(&bundle->index);
        cap->setSources(&bundle->media, &bundle->clock, &bundle->location,
                        &bundle->storage);
        cap->setPhotoPicker(&bundle->picker);
        cap->setSpeech(&bundle->speech);
        cap->setLibraryScanner(&bundle->scanner);
        cap->setEyeState(&bundle->eyes);
#ifndef Q_OS_ANDROID
        bundle->picker.setFolderChooser([cap]() {
            const QString path = nativeChooseFolder();
            cap->rememberScanFolder(path);
            return path;
        });
#endif
        cap->scanOnOpen();
    }

    return app.exec();
}
