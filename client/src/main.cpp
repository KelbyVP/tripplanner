#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QFontDatabase>
#include <QCoreApplication>

#include "TodayViewModel.h"
#include "FixtureTrip.h"
#include "SkinController.h"
#include "LeaveByViewModel.h"

static void loadBundledFonts()
{
    const QStringList fonts = {
        QStringLiteral(":/qt/qml/TripPlanner/assets/fonts/SourceSerif4-Regular.otf"),
        QStringLiteral(":/qt/qml/TripPlanner/assets/fonts/SourceSerif4-Semibold.otf"),
        QStringLiteral(":/qt/qml/TripPlanner/assets/fonts/SourceSerif4-Bold.otf"),
        QStringLiteral(":/qt/qml/TripPlanner/assets/fonts/Inter-Regular.ttf"),
        QStringLiteral(":/qt/qml/TripPlanner/assets/fonts/Inter-Medium.ttf"),
        QStringLiteral(":/qt/qml/TripPlanner/assets/fonts/Inter-SemiBold.ttf"),
        QStringLiteral(":/qt/qml/TripPlanner/assets/fonts/Inter-Italic.ttf"),
    };
    for (const QString &path : fonts)
        QFontDatabase::addApplicationFont(path);
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("TripPlanner"));
    app.setApplicationName(QStringLiteral("TripPlanner"));
    app.setApplicationVersion(QStringLiteral("0.6.0-brief06"));

    loadBundledFonts();

    // design fixture - not sync (Brief 06)
    FixtureTrip fixture;
    if (!fixture.loadFromResource(QStringLiteral(":/qt/qml/TripPlanner/fixtures/escape_day6.json")))
        fixture.loadFromResource(QStringLiteral(":/fixtures/escape_day6.json"));

    TodayViewModel todayVm;
    todayVm.setFixture(&fixture);

    LeaveByViewModel leaveByVm;
    leaveByVm.setFixture(&fixture);

    SkinController skinController;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("todayVm"), &todayVm);
    engine.rootContext()->setContextProperty(QStringLiteral("fixtureTrip"), &fixture);
    engine.rootContext()->setContextProperty(QStringLiteral("skinController"), &skinController);
    engine.rootContext()->setContextProperty(QStringLiteral("leaveByVm"), &leaveByVm);

    QString initialPage = QStringLiteral("today");
    const QStringList args = app.arguments();
    const int pageIdx = args.indexOf(QStringLiteral("--page"));
    if (pageIdx >= 0 && pageIdx + 1 < args.size())
        initialPage = args.at(pageIdx + 1);
    engine.rootContext()->setContextProperty(QStringLiteral("initialPage"), initialPage);

    const QUrl url(QStringLiteral("qrc:/qt/qml/TripPlanner/qml/main.qml"));
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.load(url);

    return app.exec();
}
