// The static QML plugin object must depend on typeregistrations.cpp (and the
// module resource objects). Without that edge, an incremental link of
// tst_qml_app can crash at startup in qt_static_plugin_TripPlannerPlugin.
// Source-tree files, not qrc.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QString>

class TstQmlPluginDeps : public QObject
{
    Q_OBJECT

private slots:
    void rootCmakeBindsTheStaticPlugin();
    void helperFileExists();
    void ninjaRebuildsThePluginWhenTyperegistrationsChange();
};

static QString repoRoot()
{
    return QStringLiteral(TP_REPO_ROOT);
}

void TstQmlPluginDeps::rootCmakeBindsTheStaticPlugin()
{
    QFile f(QDir(repoRoot()).filePath(QStringLiteral("CMakeLists.txt")));
    QVERIFY2(f.open(QIODevice::ReadOnly), "CMakeLists.txt is missing");
    const QByteArray text = f.readAll();
    QVERIFY2(text.contains("kit/cmake/TpQmlPluginDeps.cmake"),
             "root CMakeLists.txt does not include TpQmlPluginDeps.cmake");
    QVERIFY2(text.contains("tp_bind_static_qml_plugin_deps()"),
             "root CMakeLists.txt does not call tp_bind_static_qml_plugin_deps()");
}

void TstQmlPluginDeps::helperFileExists()
{
    QFile f(QDir(repoRoot()).filePath(QStringLiteral("kit/cmake/TpQmlPluginDeps.cmake")));
    QVERIFY2(f.open(QIODevice::ReadOnly), "kit/cmake/TpQmlPluginDeps.cmake is missing");
    const QByteArray text = f.readAll();
    QVERIFY2(text.contains("OBJECT_DEPENDS"),
             "TpQmlPluginDeps.cmake does not set OBJECT_DEPENDS");
    QVERIFY2(text.contains("qmltyperegistrations.cpp"),
             "TpQmlPluginDeps.cmake does not name typeregistrations.cpp");
}

void TstQmlPluginDeps::ninjaRebuildsThePluginWhenTyperegistrationsChange()
{
    const QString ninjaPath = QDir(QStringLiteral(TP_BINARY_DIR))
                                  .filePath(QStringLiteral("build.ninja"));
    QFile f(ninjaPath);
    if (!f.exists()) {
        QSKIP("build.ninja is not in this build directory");
    }
    QVERIFY2(f.open(QIODevice::ReadOnly),
             qPrintable(QStringLiteral("cannot read %1").arg(ninjaPath)));
    const QByteArray text = f.readAll();
    QVERIFY2(text.contains("TripPlannerCoreplugin_TripPlannerPlugin.cpp.obj"),
             "build.ninja does not compile the Core static QML plugin");

    const QByteArray needle = QByteArrayLiteral(
        "TripPlannerCoreplugin_TripPlannerPlugin.cpp.obj");
    int from = 0;
    bool found = false;
    while (true) {
        const int at = text.indexOf(needle, from);
        if (at < 0)
            break;
        const int lineStart = text.lastIndexOf('\n', at) + 1;
        int lineEnd = text.indexOf('\n', at);
        if (lineEnd < 0)
            lineEnd = text.size();
        const QByteArray line = text.mid(lineStart, lineEnd - lineStart);
        if (line.startsWith("build ") && line.contains("qmltyperegistrations.cpp")) {
            found = true;
            break;
        }
        from = at + needle.size();
    }
    QVERIFY2(found,
             "TripPlannerCoreplugin_TripPlannerPlugin.cpp.obj does not depend "
             "on tripplannercore_qmltyperegistrations.cpp");
}

QTEST_MAIN(TstQmlPluginDeps)
#include "tst_qml_plugin_deps.moc"
