// Link boundary: four targets, Core has no direct Qt6::Network.
// Source-tree CMakeLists.txt, not the configured cache.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>

class TstLinkBoundary : public QObject
{
    Q_OBJECT

private slots:
    void cmakeListsExists();
    void fourTargetsExist();
    void domainLinksQtCoreOnly();
    void coreDoesNotLinkQtNetwork();
    void networkTargetLinksQtNetwork();
    void networkSourcesHoldTransportAndSession();
    void coreSourcesOmitTransportAndSession();
    void appWiresSessionAndKillSwitch();
    void appLinksNetworkTarget();
    void compositionRootNamesTheRealDriveSignIn();

private:
    static QString clientRoot();
    static QString cmakeListsPath();
    static QByteArray readCmake();
    static QByteArray setBlock(const QByteArray &text, const char *name);
    static QList<QByteArray> linkStatements(const QByteArray &text,
                                            const QByteArray &target);
};

QString TstLinkBoundary::clientRoot()
{
    return QStringLiteral(TP_REPO_ROOT);
}

QString TstLinkBoundary::cmakeListsPath()
{
    return QDir(clientRoot()).filePath(QStringLiteral("host/CMakeLists.txt"));
}

QByteArray TstLinkBoundary::readCmake()
{
    QFile f(cmakeListsPath());
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

QByteArray TstLinkBoundary::setBlock(const QByteArray &text, const char *name)
{
    const QByteArray needle = QByteArray("set(") + name;
    const int start = text.indexOf(needle);
    if (start < 0)
        return {};
    const int end = text.indexOf(')', start);
    if (end < 0)
        return {};
    return text.mid(start, end - start);
}

QList<QByteArray> TstLinkBoundary::linkStatements(const QByteArray &text,
                                                  const QByteArray &target)
{
    QList<QByteArray> out;
    const QByteArray needle = QByteArray("target_link_libraries(") + target;
    int pos = 0;
    while (true) {
        const int hit = text.indexOf(needle, pos);
        if (hit < 0)
            break;
        const int end = text.indexOf(')', hit);
        if (end < 0)
            break;
        out.append(text.mid(hit, end - hit));
        pos = end + 1;
    }
    return out;
}

void TstLinkBoundary::cmakeListsExists()
{
    QVERIFY(QFileInfo(cmakeListsPath()).isFile());
}

void TstLinkBoundary::fourTargetsExist()
{
    const QByteArray host = readCmake();
    QVERIFY2(!host.isEmpty(), "host CMakeLists.txt is missing");
    QVERIFY2(host.contains("TripPlannerNetwork"), "TripPlannerNetwork is missing");
    QFile kit(QDir(clientRoot()).filePath(QStringLiteral("kit/CMakeLists.txt")));
    QVERIFY(kit.open(QIODevice::ReadOnly));
    QVERIFY2(kit.readAll().contains("TripPlannerKit"), "TripPlannerKit is missing");
    QFile app(QDir(clientRoot()).filePath(QStringLiteral("app/CMakeLists.txt")));
    QVERIFY(app.open(QIODevice::ReadOnly));
    const QByteArray appText = app.readAll();
    QVERIFY2(appText.contains("qt_add_library(TripPlannerCore"),
             "TripPlannerCore is missing");
    QVERIFY2(appText.contains("qt_add_executable(TripPlannerApp"),
             "TripPlannerApp is missing");
}

void TstLinkBoundary::domainLinksQtCoreOnly()
{
    QFile kit(QDir(clientRoot()).filePath(QStringLiteral("kit/CMakeLists.txt")));
    QVERIFY(kit.open(QIODevice::ReadOnly));
    const QByteArray text = kit.readAll();
    const QList<QByteArray> stmts = linkStatements(text, "TripPlannerKit");
    QVERIFY2(!stmts.isEmpty(), "TripPlannerKit has no target_link_libraries");
    bool sawCore = false;
    for (const QByteArray &stmt : stmts) {
        QVERIFY2(!stmt.contains("Qt6::Network") && !stmt.contains("Qt::Network"),
                 "TripPlannerKit must not link Qt Network");
        if (stmt.contains("Qt6::Core"))
            sawCore = true;
    }
    QVERIFY2(sawCore, "TripPlannerKit must link Qt6::Core");
}

void TstLinkBoundary::coreDoesNotLinkQtNetwork()
{
    QFile app(QDir(clientRoot()).filePath(QStringLiteral("app/CMakeLists.txt")));
    QVERIFY(app.open(QIODevice::ReadOnly));
    const QByteArray text = app.readAll();
    const QList<QByteArray> stmts = linkStatements(text, "TripPlannerCore");
    QVERIFY2(!stmts.isEmpty(), "TripPlannerCore has no target_link_libraries");
    for (const QByteArray &stmt : stmts) {
        QVERIFY2(!stmt.contains("Qt6::Network") && !stmt.contains("Qt::Network"),
                 "TripPlannerCore must not link Qt6::Network");
    }
}

void TstLinkBoundary::networkTargetLinksQtNetwork()
{
    const QByteArray text = readCmake();
    const QList<QByteArray> stmts = linkStatements(text, "TripPlannerNetwork");
    QVERIFY2(!stmts.isEmpty(), "TripPlannerNetwork has no target_link_libraries");
    bool sawNetwork = false;
    for (const QByteArray &stmt : stmts) {
        if (stmt.contains("Qt6::Network"))
            sawNetwork = true;
    }
    QVERIFY2(sawNetwork, "TripPlannerNetwork must link Qt6::Network");
}

void TstLinkBoundary::networkSourcesHoldTransportAndSession()
{
    const QByteArray text = readCmake();
    const QByteArray sources = setBlock(text, "TP_NETWORK_SOURCES");
    QVERIFY2(!sources.isEmpty(), "set(TP_NETWORK_SOURCES) is missing");
    QVERIFY2(sources.contains("QNetworkArtworkTransport.cpp"),
             "QNetworkArtworkTransport.cpp is not in TP_NETWORK_SOURCES");
    QVERIFY2(sources.contains("ServerSession.cpp"),
             "ServerSession.cpp is not in TP_NETWORK_SOURCES");
}

void TstLinkBoundary::coreSourcesOmitTransportAndSession()
{
    const QByteArray text = readCmake();
    const QByteArray sources = setBlock(text, "TP_SOURCES");
    QVERIFY2(!sources.isEmpty(), "set(TP_SOURCES) is missing");
    QVERIFY2(!sources.contains("QNetworkArtworkTransport.cpp"),
             "QNetworkArtworkTransport.cpp must not join TP_SOURCES");
    QVERIFY2(!sources.contains("ServerSession.cpp"),
             "ServerSession.cpp must not join TP_SOURCES");
}

void TstLinkBoundary::appWiresSessionAndKillSwitch()
{
    QFile f(QDir(clientRoot()).filePath(QStringLiteral("app/AppServices.cpp")));
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray src = f.readAll();
    QVERIFY2(src.contains("TodayViewModel::setCreateAttach(&ArtworkSession::attachTo)"),
             "App must attach ArtworkSession before QML create()");
    QVERIFY2(src.contains("installBlockedQmlNetwork"),
             "App must install the QML network kill switch");
}

void TstLinkBoundary::appLinksNetworkTarget()
{
    QFile app(QDir(clientRoot()).filePath(QStringLiteral("app/CMakeLists.txt")));
    QVERIFY(app.open(QIODevice::ReadOnly));
    const QByteArray text = app.readAll();
    const QList<QByteArray> stmts = linkStatements(text, "TripPlannerApp");
    QVERIFY2(!stmts.isEmpty(), "TripPlannerApp has no target_link_libraries");
    bool sawNetwork = false;
    for (const QByteArray &stmt : stmts) {
        if (stmt.contains("TripPlannerNetwork"))
            sawNetwork = true;
    }
    QVERIFY2(sawNetwork, "TripPlannerApp must link TripPlannerNetwork");
}

void TstLinkBoundary::compositionRootNamesTheRealDriveSignIn()
{
    // The 0.6.29 release shipped the Drive offer with nothing in production
    // naming the wire or the sign-in: both objects are static-library members,
    // no translation unit the app links referenced either, and the linker
    // dropped them - so the published arm64 APK answered "Connect Google
    // Drive" with a sign-in that could never start and carried neither the
    // client id nor googleapis.com. The composition root that attaches the
    // Memories ViewModel must name the real sign-in, the real wire, and both
    // wiring calls, in a .cpp the app target compiles - and it must plant no
    // fake where the real one belongs.
    QFile attach(QDir(clientRoot()).filePath(QStringLiteral("app/SessionAttach.cpp")));
    QVERIFY2(attach.open(QIODevice::ReadOnly), "app/SessionAttach.cpp is missing");
    const QByteArray src = attach.readAll();
    QVERIFY2(src.contains("DriveConsentSignIn"),
             "Production must name the real Drive sign-in, or the linker "
             "drops it and the baked-in client id goes with it");
    QVERIFY2(src.contains("DriveUploadTransport"),
             "Production must name the real Drive wire");
    QVERIFY2(src.contains("setDriveSignIn("),
             "The composition root must hand MemoriesViewModel the sign-in");
    QVERIFY2(src.contains("setDriveBackup("),
             "The composition root must hand MemoriesViewModel the backup plan");
    QVERIFY2(!src.contains("Fake"),
             "No fake belongs in the production composition root");
    QVERIFY2(src.contains("FileKeyValueStore"),
             "The composition root must name the key/value backing that holds the "
             "secret and the persisted target");
    QVERIFY2(src.contains("KeyValueSecretStore"),
             "The composition root must wrap the key/value store in the secret "
             "seam that resolves a token_ref at send time");
    QVERIFY2(!src.contains("DriveProcessSecretStore"),
             "The in-process secret store is deleted with this PR");
}

QTEST_MAIN(TstLinkBoundary)
#include "tst_link_boundary.moc"
