#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QCoreApplication>

#include "Fonts.h"
#include "LiveAssets.h"
#include "QmlNetworkKillSwitch.h"
#include "SkinController.h"

#ifdef Q_OS_ANDROID
void tpRunFaceProbe();
#endif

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
    // Must stay in scope until after every engine dies. Today holds raw pointers into session.
    LiveAssets assets;

    // Gate-only: load the QML module (the ABI-sensitive import) and exit.
    if (args.contains(QStringLiteral("--smoke"))) {
        TpQmlKillSwitch killSwitch;
        QQmlApplicationEngine engine;
        killSwitch.reset(tpInstallQmlNetworkKillSwitch(&engine));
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

    TpQmlKillSwitch killSwitch;
    QQmlApplicationEngine engine;
    killSwitch.reset(tpInstallQmlNetworkKillSwitch(&engine));
    engine.setInitialProperties({{QStringLiteral("initialPage"), initialPage}});

    const QUrl url(QStringLiteral("qrc:/qt/qml/TripPlanner/qml/main.qml"));
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.load(url);

    return app.exec();
}
