// SessionAttach.cpp: the two attachTo overloads live in app so Host never
// includes a ViewModel header. Cross-attach cases belong here, not in host.
#include "TpNoModalDialogs.h"
#include "SessionInstall.h"

#include <QtTest>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QWindow>

#include "ArtworkSession.h"
#include "AssetChannel.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "ITripRepository.h"
#include "LeaveByViewModel.h"
#include "PackViewModel.h"
#include "PlanViewModel.h"
#include "money/MoneyViewModel.h"
#include "prepare/PrepareViewModel.h"
#include "capture/CaptureClock.h"
#include "capture/CaptureController.h"
#include "support/FakeCaptureSources.h"
#include "FrameViewModel.h"
#include "memories/MemoriesViewModel.h"
#include "faces/FaceIndex.h"
#include "fake/FakeScreenBackend.h"
#include "media/ScreenVerdict.h"
#include "screening/FileScreenMedia.h"
#include "screening/ScreeningService.h"
#include "screening/ScreeningViewModel.h"
#include "capture/CaptureIndex.h"
#include "fake/FakePlatformServices.h"
#include "platform/IPlatformServices.h"
#include "PackingDescriptor.h"
#include "MemoriesDescriptor.h"
#include "PortsViewModel.h"
#include "SkinController.h"
#include "TodayViewModel.h"

class TstSessionAttach : public QObject
{
    Q_OBJECT

private slots:
    void init();
    // Declared first. pointDriveAt's backup objects are process-lifetime, and
    // the pass under lines 119-142 runs only on that first attach.
    void nullViewModelSkipsTheDriveWire();
    void firstDriveAttachRunsThePassAfterTheFrame();
    void aPlainWindowIsNotTheQuickWindow();
    void wireAfterTheSessionIsGone();
    void finishReturnsWhenTheIndexIsGone();
    void recentChangedBailsWhenMemoriesIsGone();
    void aSecondWireReplacesTheRefreshConnection();
    void recentChangedStartsTheBackupPass();
    void channelChangeWithNoIndexDoesNotIngest();
    void aRemoteRowIsIngestedIntoTheOpenIndex();
    void sessionBindsRepositoryToToday();
    void bothAttachOrdersHandOutTheOneRepository();
    void destroyingTheSessionLeavesNoDanglingRepositoryInLeaveBy();
    void destroyingLeaveByLeavesNoDanglingViewModelInTheSession();
    void attachingANullViewModelOfEitherKindIsANoOp();
    void bothAttachOrdersHandPortsTheOneRepository();
    void portsWithoutASessionStaysEmpty();
    void bothAttachOrdersHandPackTheOneRepository();
    void packWithoutASessionStaysEmpty();
    void bothAttachOrdersHandPrepareTheOneRepository();
    void prepareWithoutASessionStaysEmpty();
    void destroyingTheSessionLeavesNoDanglingRepositoryInPrepare();
    void packingEnvWiresASeparateIdentity();
    void memoriesEnvWiresASeparateIdentity();
    void releaseAfterTheFrameWaitsForTheCaptureIndex();
    void bothAttachOrdersHandMemoriesTheIndex();
    void memoriesWithoutASessionStaysEmpty();
    void memoriesReattachDisconnectsAndIdleRefreshGuards();
    void memoriesRefreshesOnRecentChangedWithoutQml();
    void screeningTakesTheIndexWithNoSessionAndNoNull();
    void bothAttachOrdersHandTheFrameTheOneRepository();
    void theFrameWithoutASessionPaintsTheFixtureTrip();
    void destroyingTheSessionLeavesNoDanglingRepositoryInTheFrame();
    void aSecondSessionRepointsLeaveByAndTheDeadOneNeverTakesItBack();
    void createAttachesIdleChannelWhenEnvUnset();
    void attachToNullIsNoOp();
    void bothCreateOrdersHandLeaveByTheOneRepositoryWithAFeed();
    void bothOrdersLeaveExactlyOneSessionOwnedByToday();
    void anIdleSessionKeepsTheLookLockStrings();
    void attachInstalledHandsEachKindOfViewModelTheSessionsRepository();
    void attachInstalledHandsMemoriesAndScreeningTheIndex();
    void attachInstalledIgnoresAnObjectItDoesNotKnow();
    void planAndMoneyRePointAcrossAttachOrdersAndSessionTeardown();
    void freshInstancesSurviveQmlGarbageCollectionAndDieWithTheirEngine();
    void lateFaceIndexAndScreeningPropagateToAttachedMemories();
    void approvePersistsTheShareOnTheCaptureLedger();
};

namespace {

void clearIdentityEnv()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_EMAIL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_PACKING_EMAIL");
    qunsetenv("TP_PACKING_PASSWORD");
    qunsetenv("TP_MEMORIES_EMAIL");
    qunsetenv("TP_MEMORIES_PASSWORD");
    qunsetenv("TP_TRIP_ID");
    qunsetenv("TP_TRIP_RESERVATION");
    qunsetenv("TP_LIVE_DATE");
}

void createLeaveByLike(LeaveByViewModel *leaveBy)
{
    leaveBy->setTripRepository(FixtureRepository::instance());
    ArtworkSession::attachTo(leaveBy);
}

// The production CaptureIndex is a function-local static whose directory is
// fixed by the first wireProduction. Keep that directory for the process.
QTemporaryDir &pinnedProductionRoot()
{
    static QTemporaryDir dir;
    return dir;
}

void activateSignal(QObject *sender, const char *signature)
{
    const int index = sender->metaObject()->indexOfSignal(signature);
    if (index < 0)
        QFAIL(signature);
    QMetaObject::activate(sender, index, nullptr);
}

// One scripted HTTP listener. Enough for the memories list the session channel
// pulls; unknown paths answer 404.
struct ScriptHttp
{
    QTcpServer server;
    QHash<QString, QByteArray> scripts;

    bool start()
    {
        QObject::connect(&server, &QTcpServer::newConnection, [this]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, [this, sock]() {
                sock->setProperty("tp_buf",
                                  sock->property("tp_buf").toByteArray() + sock->readAll());
                const QByteArray req = sock->property("tp_buf").toByteArray();
                const int headerEnd = req.indexOf("\r\n\r\n");
                if (headerEnd < 0)
                    return;
                const QByteArray head = req.left(headerEnd);
                int bodyLen = 0;
                for (const QByteArray &ln : head.split('\n')) {
                    const QByteArray tr = ln.trimmed().toLower();
                    if (tr.startsWith("content-length:"))
                        bodyLen = tr.mid(15).trimmed().toInt();
                }
                if (bodyLen > 0 && req.size() < headerEnd + 4 + bodyLen)
                    return;
                const int lineEnd = head.indexOf("\r\n");
                const QString line = QString::fromLatin1(head.left(lineEnd));
                const int space = line.indexOf(QLatin1Char(' '));
                const QString method = line.left(space);
                const int pathStart = space + 1;
                const int pathEnd = line.indexOf(QLatin1Char(' '), pathStart);
                QString path = line.mid(pathStart, pathEnd - pathStart);
                const int qMark = path.indexOf(QLatin1Char('?'));
                if (qMark >= 0)
                    path.truncate(qMark);
                const QByteArray body = scripts.value(method + QLatin1Char(' ') + path);
                const int status = body.isEmpty() && !scripts.contains(method + QLatin1Char(' ') + path)
                    ? 404 : 200;
                const QByteArray payload = body;
                const QByteArray hdr = QByteArrayLiteral("HTTP/1.1 ")
                    + QByteArray::number(status) + QByteArrayLiteral(" OK\r\n")
                    + QByteArrayLiteral("Content-Type: application/json\r\n")
                    + QByteArrayLiteral("Content-Length: ") + QByteArray::number(payload.size())
                    + QByteArrayLiteral("\r\nConnection: close\r\n\r\n");
                sock->write(hdr + payload);
                sock->disconnectFromHost();
            });
            QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        });
        return server.listen(QHostAddress::LocalHost, 0);
    }

    QString baseUrl() const
    {
        return QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
    }

    void script(const QString &method, const QString &path, const QJsonObject &body)
    {
        scripts.insert(method + QLatin1Char(' ') + path,
                       QJsonDocument(body).toJson(QJsonDocument::Compact));
    }
};

} // namespace

void TstSessionAttach::nullViewModelSkipsTheDriveWire()
{
    // ensureProduction's setIndex emits recentChanged before pointDriveAt.
    // Dropping the view model there is the one way into the null return:
    // both call sites otherwise pass a live view model and a live index.
    QVERIFY(pinnedProductionRoot().isValid());
    CaptureController::setProductionRootForTest(pinnedProductionRoot().path());
    auto *cap = CaptureController::instance();
    auto *memories = new MemoriesViewModel(nullptr);
    bool armed = true;
    bool saw = false;
    const QMetaObject::Connection killer = QObject::connect(
        cap, &CaptureController::recentChanged, cap, [&armed, &saw, memories]() {
            if (!armed)
                return;
            armed = false;
            saw = true;
            delete memories;
        });

    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    ArtworkSession::attachTo(memories);
    QObject::disconnect(killer);
    QVERIFY(saw);
    QVERIFY(cap->index() != nullptr);
}

void TstSessionAttach::firstDriveAttachRunsThePassAfterTheFrame()
{
    auto *cap = CaptureController::instance();
    QVERIFY(cap->index() != nullptr);
    const QString root = cap->index()->mediaRoot();
    QVERIFY(QDir().mkpath(root));
    const QString scope = platformServices()->deviceId();
    QJsonObject target;
    target.insert(QStringLiteral("scope"), scope);
    target.insert(QStringLiteral("provider"), QStringLiteral("google_drive"));
    target.insert(QStringLiteral("account_id"), QStringLiteral("kelby"));
    target.insert(QStringLiteral("folder_id"), QStringLiteral("folder-1"));
    target.insert(QStringLiteral("token_ref"),
                  QStringLiteral("tripplanner.drive.token.") + scope);
    QJsonObject doc;
    doc.insert(scope, target);
    QFile file(QDir(root).filePath(QStringLiteral("targets.json")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(doc).toJson(QJsonDocument::Compact));
    file.close();

    QQuickWindow window;
    window.show();
    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    MemoriesViewModel memories(nullptr);
    QSignalSpy drive(&memories, &MemoriesViewModel::driveChanged);
    ArtworkSession::attachTo(&memories);
    QCOMPARE(memories.index(), nullptr);

    ArtworkSession::releaseAfterFirstFrame();
    QCoreApplication::processEvents();
    activateSignal(&window, "frameSwapped()");
    QCoreApplication::processEvents();
    QVERIFY(drive.count() >= 2);
    QVERIFY(memories.driveConnected());

    ArtworkSession::releaseAfterFirstFrame();
    QCOMPARE(memories.index(), cap->index());
}

void TstSessionAttach::aPlainWindowIsNotTheQuickWindow()
{
    QWindow plain;
    plain.show();
    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachTo(&memories);
    QCOMPARE(memories.index(), CaptureController::instance()->index());
}

void TstSessionAttach::wireAfterTheSessionIsGone()
{
    QQuickWindow window;
    window.show();
    auto *today = new TodayViewModel(nullptr);
    ArtworkSession::attachTo(today);
    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachTo(&memories);
    QCOMPARE(memories.index(), nullptr);
    delete today;
    ArtworkSession::releaseAfterFirstFrame();
    QCOMPARE(memories.index(), nullptr);
}

void TstSessionAttach::finishReturnsWhenTheIndexIsGone()
{
    auto *cap = CaptureController::instance();
    CaptureIndex *saved = cap->index();
    cap->setIndex(nullptr);
    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachTo(&memories);
    QCOMPARE(memories.index(), nullptr);
    activateSignal(cap, "productionIndexReady()");
    QCOMPARE(memories.index(), nullptr);
    cap->setIndex(saved);
}

void TstSessionAttach::recentChangedBailsWhenMemoriesIsGone()
{
    auto *cap = CaptureController::instance();
    CaptureIndex *saved = cap->index();
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FileCaptureIndex idx(tmp.path(), *platformServices());
    cap->setIndex(&idx);

    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    auto *first = new MemoriesViewModel(nullptr);
    ArtworkSession::attachTo(first);
    QCOMPARE(first->index(), static_cast<CaptureIndex *>(&idx));

    cap->setIndex(nullptr);
    auto *second = new MemoriesViewModel(nullptr);
    ArtworkSession::attachTo(second);
    delete second;

    QSignalSpy items(first, &MemoriesViewModel::itemsChanged);
    CaptureRecord row;
    row.id = QStringLiteral("local-kept");
    row.kind = QStringLiteral("photo");
    row.dayDate = QStringLiteral("2026-09-28");
    QVERIFY(idx.append(row));
    cap->setIndex(&idx);
    QCOMPARE(items.count(), 0);
    QCOMPARE(first->count(), 0);

    delete first;
    cap->setIndex(saved);
}

void TstSessionAttach::aSecondWireReplacesTheRefreshConnection()
{
    auto *cap = CaptureController::instance();
    CaptureIndex *saved = cap->index();
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FileCaptureIndex idx(tmp.path(), *platformServices());
    cap->setIndex(&idx);

    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    MemoriesViewModel first(nullptr);
    ArtworkSession::attachTo(&first);
    MemoriesViewModel second(nullptr);
    ArtworkSession::attachTo(&second);
    QCOMPARE(second.index(), static_cast<CaptureIndex *>(&idx));

    CaptureRecord row;
    row.id = QStringLiteral("local-2");
    row.kind = QStringLiteral("photo");
    row.dayDate = QStringLiteral("2026-09-28");
    QVERIFY(idx.append(row));
    cap->setIndex(&idx);
    QVERIFY(second.hasItems());
    QCOMPARE(second.count(), 1);
    QCOMPARE(first.count(), 0);

    cap->setIndex(saved);
}

void TstSessionAttach::recentChangedStartsTheBackupPass()
{
    auto *cap = CaptureController::instance();
    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachTo(&memories);
    QSignalSpy drive(&memories, &MemoriesViewModel::driveChanged);
    cap->setIndex(cap->index());
    // refresh() emits one driveChanged; the pass emits the second.
    QVERIFY(drive.count() >= 2);
}

void TstSessionAttach::channelChangeWithNoIndexDoesNotIngest()
{
    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    auto *session = today.findChild<ArtworkSession *>();
    QVERIFY(session);
    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachTo(&memories);
    QVERIFY(memories.index() != nullptr);
    memories.setIndex(nullptr);
    AssetChannel *ch = session->channel(kMemoriesDescriptor);
    QVERIFY(ch);
    ch->refreshMemories();
    QCOMPARE(memories.index(), nullptr);
}

void TstSessionAttach::aRemoteRowIsIngestedIntoTheOpenIndex()
{
    ScriptHttp http;
    QVERIFY(http.start());
    QJsonObject record;
    record.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject auth;
    auth.insert(QStringLiteral("token"), QStringLiteral("tok"));
    auth.insert(QStringLiteral("record"), record);
    http.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"), auth);

    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("m0"));
    row.insert(QStringLiteral("created_by"), QStringLiteral("u1"));
    row.insert(QStringLiteral("kind"), QStringLiteral("photo"));
    row.insert(QStringLiteral("caption"), QStringLiteral("from ship"));
    row.insert(QStringLiteral("media"), QStringLiteral("a.jpg"));
    QJsonArray items;
    items.append(row);
    QJsonObject list;
    list.insert(QStringLiteral("items"), items);
    list.insert(QStringLiteral("totalPages"), 1);
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/memories/records"), list);
    QJsonObject token;
    token.insert(QStringLiteral("token"), QStringLiteral("ft"));
    http.script(QStringLiteral("POST"), QStringLiteral("/api/files/token"), token);
    QJsonObject fileBody;
    fileBody.insert(QStringLiteral("ok"), true);
    http.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/memories/m0/a.jpg"), fileBody);

    qputenv("TP_URL", http.baseUrl().toUtf8());
    qputenv("TP_MEMORIES_EMAIL", "kelby@example.com");
    qputenv("TP_MEMORIES_PASSWORD", "secret");

    auto *cap = CaptureController::instance();
    CaptureIndex *saved = cap->index();
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FileCaptureIndex idx(tmp.path(), *platformServices());
    CaptureRecord local;
    local.id = QStringLiteral("local-1");
    local.remoteId = QStringLiteral("m0");
    local.kind = QStringLiteral("photo");
    local.dayDate = QStringLiteral("2026-09-28");
    QVERIFY(idx.append(local));
    cap->setIndex(&idx);

    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachTo(&memories);
    ArtworkSession::releaseAfterFirstFrame();
    QTRY_COMPARE(idx.get(QStringLiteral("local-1")).caption, QStringLiteral("from ship"));
    QCOMPARE(idx.get(QStringLiteral("local-1")).bytes, qint64(QByteArrayLiteral("{\"ok\":true}").size()));

    cap->setIndex(saved);
}

void TstSessionAttach::init()
{
    clearIdentityEnv();
    SessionInstall::clear();
}

void TstSessionAttach::sessionBindsRepositoryToToday()
{
    ArtworkSession session;
    ITripRepository *repo = session.tripRepository();
    QVERIFY(repo);

    QFile src(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/app/SessionAttach.cpp"));
    QVERIFY(src.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(src.readAll());
    QVERIFY(text.contains(QStringLiteral("setTripRepository")));

    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    QCOMPARE(today.fixtureBanner(), QStringLiteral("design fixture - not sync"));
    QVERIFY(today.syncChip().isEmpty());
}

void TstSessionAttach::bothAttachOrdersHandOutTheOneRepository()
{
    {
        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);

        LeaveByViewModel leaveBy(nullptr);
        createLeaveByLike(&leaveBy);
        QCOMPARE(leaveBy.tripRepository(), session->tripRepository());
        QVERIFY(leaveBy.tripRepository() != FixtureRepository::instance());
        QCOMPARE(today.findChildren<ArtworkSession *>().size(), qsizetype(1));
    }

    {
        LeaveByViewModel leaveBy(nullptr);
        createLeaveByLike(&leaveBy);
        QCOMPARE(leaveBy.tripRepository(), FixtureRepository::instance());

        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);
        ITripRepository *const repo = session->tripRepository();
        QCOMPARE(session->tripRepository(), repo);
        QCOMPARE(leaveBy.tripRepository(), repo);
        QCOMPARE(today.findChildren<ArtworkSession *>().size(), qsizetype(1));
    }
}

void TstSessionAttach::destroyingTheSessionLeavesNoDanglingRepositoryInLeaveBy()
{
    LeaveByViewModel leaveBy(nullptr);

    auto *today = new TodayViewModel(nullptr);
    ArtworkSession::attachTo(today);
    auto *session = today->findChild<ArtworkSession *>();
    QVERIFY(session);
    createLeaveByLike(&leaveBy);
    QCOMPARE(leaveBy.tripRepository(), session->tripRepository());

    delete today;
    QCOMPARE(leaveBy.tripRepository(), FixtureRepository::instance());

    leaveBy.setBufferMinutes(15);
    LeaveByViewModel control(nullptr);
    control.setTripRepository(FixtureRepository::instance());
    control.setBufferMinutes(15);
    QCOMPARE(leaveBy.hasLeaveBy(), control.hasLeaveBy());
    QCOMPARE(leaveBy.leaveBy(), control.leaveBy());
}

void TstSessionAttach::destroyingLeaveByLeavesNoDanglingViewModelInTheSession()
{
    auto *early = new LeaveByViewModel(nullptr);
    createLeaveByLike(early);
    delete early;

    auto *today = new TodayViewModel(nullptr);
    ArtworkSession::attachTo(today);
    auto *session = today->findChild<ArtworkSession *>();
    QVERIFY(session);

    auto *late = new LeaveByViewModel(nullptr);
    createLeaveByLike(late);
    QCOMPARE(late->tripRepository(), session->tripRepository());
    delete late;

    delete today;

    LeaveByViewModel after(nullptr);
    createLeaveByLike(&after);
    QCOMPARE(after.tripRepository(), FixtureRepository::instance());
}

void TstSessionAttach::attachingANullViewModelOfEitherKindIsANoOp()
{
    ArtworkSession::attachTo(static_cast<TodayViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<LeaveByViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<PortsViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<PackViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<PrepareViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<MemoriesViewModel *>(nullptr));

    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    auto *session = today.findChild<ArtworkSession *>();
    QVERIFY(session);

    LeaveByViewModel leaveBy(nullptr);
    createLeaveByLike(&leaveBy);
    QCOMPARE(leaveBy.tripRepository(), session->tripRepository());

    ArtworkSession::attachTo(static_cast<TodayViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<LeaveByViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<PortsViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<PackViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<PrepareViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<MemoriesViewModel *>(nullptr));
    QCOMPARE(today.findChildren<ArtworkSession *>().size(), qsizetype(1));
    QCOMPARE(leaveBy.tripRepository(), session->tripRepository());
}

void TstSessionAttach::bothAttachOrdersHandPortsTheOneRepository()
{
    {
        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);

        PortsViewModel ports(nullptr);
        ArtworkSession::attachTo(&ports);
        QCOMPARE(ports.tripRepository(), session->tripRepository());
        QVERIFY(ports.tripRepository() != FixtureRepository::instance());
    }

    {
        PortsViewModel ports(nullptr);
        ArtworkSession::attachTo(&ports);
        QCOMPARE(ports.tripRepository(), nullptr);
        QVERIFY(ports.isEmpty());

        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);
        QCOMPARE(ports.tripRepository(), session->tripRepository());
    }
}

void TstSessionAttach::bothAttachOrdersHandTheFrameTheOneRepository()
{
    // TDD 01 6.4.13. The frame sits over every screen, so whichever half of the
    // shell builds first, one repository answers it.
    {
        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);

        FrameViewModel frame(nullptr);
        ArtworkSession::attachTo(&frame);
        QCOMPARE(frame.tripRepository(), session->tripRepository());
    }

    {
        FrameViewModel frame(nullptr);
        ArtworkSession::attachTo(&frame);
        QCOMPARE(frame.tripRepository(), FixtureRepository::instance());

        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);
        QCOMPARE(frame.tripRepository(), session->tripRepository());
    }

    ArtworkSession::attachTo(static_cast<FrameViewModel *>(nullptr));
}

void TstSessionAttach::theFrameWithoutASessionPaintsTheFixtureTrip()
{
    // Unlike Ports, an unattached frame falls back to the design fixture:
    // Leave-by resolves the same way, because the frame names the trip the
    // screens are painting and on this build that IS the fixture.
    FrameViewModel frame(nullptr);
    ArtworkSession::attachTo(&frame);
    QCOMPARE(frame.tripRepository(), FixtureRepository::instance());
    QVERIFY(frame.tripLine().startsWith(QStringLiteral("Escape")));
}

void TstSessionAttach::destroyingTheSessionLeavesNoDanglingRepositoryInTheFrame()
{
    // The session owns the repository the frame is reading. The destroy hook
    // has to point the frame at the fixture before that repository is freed.
    FrameViewModel frame(nullptr);

    auto *today = new TodayViewModel(nullptr);
    ArtworkSession::attachTo(today);
    auto *session = today->findChild<ArtworkSession *>();
    QVERIFY(session);
    ArtworkSession::attachTo(&frame);
    ITripRepository *const sessionRepo = session->tripRepository();
    QVERIFY(sessionRepo != FixtureRepository::instance());
    QCOMPARE(frame.tripRepository(), sessionRepo);

    delete today;
    QCOMPARE(frame.tripRepository(), FixtureRepository::instance());
    frame.refresh();
    QVERIFY(frame.tripLine().startsWith(QStringLiteral("Escape")));
}

void TstSessionAttach::portsWithoutASessionStaysEmpty()
{
    PortsViewModel ports(nullptr);
    ArtworkSession::attachTo(&ports);
    QCOMPARE(ports.tripRepository(), nullptr);
    QVERIFY(ports.isEmpty());
}

void TstSessionAttach::bothAttachOrdersHandPackTheOneRepository()
{
    {
        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);

        PackViewModel pack(nullptr);
        ArtworkSession::attachTo(&pack);
        QCOMPARE(pack.tripRepository(), session->tripRepository());
        QVERIFY(pack.tripRepository() != FixtureRepository::instance());
    }

    {
        PackViewModel pack(nullptr);
        ArtworkSession::attachTo(&pack);
        QCOMPARE(pack.tripRepository(), nullptr);
        QVERIFY(pack.isEmpty());

        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);
        QCOMPARE(pack.tripRepository(), session->tripRepository());
    }
}

void TstSessionAttach::packWithoutASessionStaysEmpty()
{
    PackViewModel pack(nullptr);
    ArtworkSession::attachTo(&pack);
    QCOMPARE(pack.tripRepository(), nullptr);
    QVERIFY(pack.isEmpty());
}

void TstSessionAttach::bothAttachOrdersHandPrepareTheOneRepository()
{
    {
        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);

        PrepareViewModel prepare(static_cast<QObject *>(nullptr));
        ArtworkSession::attachTo(&prepare);
        QCOMPARE(prepare.tripRepository(), session->tripRepository());
        QVERIFY(prepare.tripRepository() != FixtureRepository::instance());
    }

    {
        PrepareViewModel prepare(static_cast<QObject *>(nullptr));
        ArtworkSession::attachTo(&prepare);
        QCOMPARE(prepare.tripRepository(), nullptr);

        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);
        QCOMPARE(prepare.tripRepository(), session->tripRepository());
    }
}

void TstSessionAttach::prepareWithoutASessionStaysEmpty()
{
    PrepareViewModel prepare(static_cast<QObject *>(nullptr));
    ArtworkSession::attachTo(&prepare);
    QCOMPARE(prepare.tripRepository(), nullptr);
    ArtworkSession::attachTo(static_cast<PrepareViewModel *>(nullptr));
}


void TstSessionAttach::destroyingTheSessionLeavesNoDanglingRepositoryInPrepare()
{
    PrepareViewModel prepare(static_cast<QObject *>(nullptr));

    auto *today = new TodayViewModel(nullptr);
    ArtworkSession::attachTo(today);
    auto *session = today->findChild<ArtworkSession *>();
    QVERIFY(session);
    ArtworkSession::attachTo(&prepare);
    QCOMPARE(prepare.tripRepository(), session->tripRepository());

    delete today;
    QCOMPARE(prepare.tripRepository(), nullptr);
}

void TstSessionAttach::packingEnvWiresASeparateIdentity()
{
    qputenv("TP_URL", "http://packing.test");
    qputenv("TP_PACKING_EMAIL", "kelby@example.com");
    qputenv("TP_PACKING_PASSWORD", "secret");
    qputenv("TP_TRIP_ID", "trip1");
    ArtworkSession session;
    session.configureFromEnvironment();
    AssetChannel *packing = session.channel(kPackingDescriptor);
    QVERIFY(packing);
    QCOMPARE(packing->password(), QStringLiteral("secret"));
    AssetChannel *memories = session.channel(kMemoriesDescriptor);
    QVERIFY(memories);
    QVERIFY(memories->password().isEmpty());
}

void TstSessionAttach::memoriesEnvWiresASeparateIdentity()
{
    qputenv("TP_URL", "http://memories.test");
    qputenv("TP_MEMORIES_EMAIL", "kelby@example.com");
    qputenv("TP_MEMORIES_PASSWORD", "secret");
    ArtworkSession session;
    session.configureFromEnvironment();
    AssetChannel *memories = session.channel(kMemoriesDescriptor);
    QVERIFY(memories);
    QCOMPARE(memories->password(), QStringLiteral("secret"));

    qputenv("TP_MEMORIES_EMAIL", "artwork-client@tripplanner.local");
    qputenv("TP_MEMORIES_PASSWORD", "secret");
    ArtworkSession denied;
    denied.configureFromEnvironment();
    AssetChannel *blocked = denied.channel(kMemoriesDescriptor);
    QVERIFY(blocked);
    QVERIFY(blocked->password().isEmpty());
}

void TstSessionAttach::releaseAfterTheFrameWaitsForTheCaptureIndex()
{
    // The photo ledger loads after the first frame. Memories and Drive used
    // to read the index in that same turn, and a null index aborted the
    // process before Today stayed on screen.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    CaptureController::deferStartupScan();
    QQmlEngine engine;
    CaptureController *cap = CaptureController::create(&engine, nullptr);
    if (cap->index()) {
        // wireProduction already ran. The deferred ledger walk cannot be
        // staged again. A window still holds the memories wire until release.
        QQuickWindow window;
        window.show();
        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        MemoriesViewModel memories(nullptr);
        ArtworkSession::attachTo(&memories);
        QCOMPARE(memories.index(), nullptr);
        ArtworkSession::releaseAfterFirstFrame();
        QVERIFY(memories.index() != nullptr);
        CaptureController::cancelStartupHoldForTest();
        CaptureController::setProductionRootForTest(QString());
        return;
    }
    QVERIFY(cap->index() == nullptr);

    QQuickWindow window;
    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachTo(&memories);

    CaptureController::releaseStartupScan();
    QVERIFY(cap->index() != nullptr);
    ArtworkSession::releaseAfterFirstFrame();
    QVERIFY(memories.index() == nullptr);
    QTRY_VERIFY(memories.index() != nullptr);

    CaptureController::cancelStartupHoldForTest();
    CaptureController::setProductionRootForTest(QString());
}

void TstSessionAttach::bothAttachOrdersHandMemoriesTheIndex()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    {
        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);
        MemoriesViewModel memories(nullptr);
        ArtworkSession::attachTo(&memories);
        QVERIFY(memories.index() != nullptr);
    }
    {
        MemoriesViewModel memories(nullptr);
        ArtworkSession::attachTo(&memories);
        QCOMPARE(memories.index(), nullptr);
        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        QVERIFY(memories.index() != nullptr);
    }
    CaptureController::instance()->setIndex(nullptr);
    CaptureController::setProductionRootForTest(QString());
}

void TstSessionAttach::memoriesWithoutASessionStaysEmpty()
{
    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachTo(&memories);
    QCOMPARE(memories.index(), nullptr);
    QVERIFY(!memories.hasItems());
}

void TstSessionAttach::memoriesReattachDisconnectsAndIdleRefreshGuards()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    auto *session = today.findChild<ArtworkSession *>();
    QVERIFY(session);
    MemoriesViewModel first(nullptr);
    ArtworkSession::attachTo(&first);
    MemoriesViewModel second(nullptr);
    ArtworkSession::attachTo(&second);
    second.setIndex(nullptr);
    AssetChannel *ch = session->channel(kMemoriesDescriptor);
    QVERIFY(ch);
    ch->refreshMemories();
    CaptureController::setProductionRootForTest(QString());
}

void TstSessionAttach::memoriesRefreshesOnRecentChangedWithoutQml()
{
    // The binding repro: shutter auto-save commits, Memories stays empty until
    // a restart. At 0.6.13 the refresh depended on the memories page delegate's
    // QML Connections block - instantiated only because the camera opens from
    // Memories. SessionAttach now holds the direct C++ connection, so a commit
    // reaches the list with no tab switch and no QML delegate alive.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    auto *cap = CaptureController::instance();
    // The production wiring is one-shot for the process, so this test points
    // the controller at its own index instead of depending on whether an
    // earlier case already spent it.
    FakePlatformServices platform;
    FileCaptureIndex idx(QDir(tmp.path()).filePath(QStringLiteral("captures")),
                         platform);
    cap->setPlatform(&platform);
    cap->setIndex(&idx);
    cap->setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
    cap->setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));

    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    cap->setSources(&media, &clock, &location, &storage);
    DayIdentityRow day;
    day.date = QDate(2026, 9, 28);
    day.id = QStringLiteral("day_02");
    day.portName = QStringLiteral("Halifax");
    day.segmentTimeOffsetMin = 0;
    cap->setDayStamp(dayStampFrom(&day));

    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachTo(&memories);
    QVERIFY(memories.index() != nullptr);

    QVERIFY(!memories.hasItems());
    QCOMPARE(memories.emptyLine(), QStringLiteral("Nothing captured."));

    // Shutter auto-save: CaptureSession commits the take, refreshRecent fires,
    // and the direct connection rebuilds the memories list.
    cap->takePhoto();
    QVERIFY(memories.hasItems());
    QCOMPARE(memories.count(), 1);
    QVERIFY(memories.emptyLine().isEmpty());

    // Voice rides the same direct C++ wire (seam spec §4.4): hold-to-talk
    // commits must reach Memories with no QML Connections alive either.
    cap->startVoice();
    cap->stopVoice();
    QTRY_COMPARE(memories.count(), 2);

    QFile src(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/app/SessionAttach.cpp"));
    QVERIFY(src.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY(QString::fromUtf8(src.readAll())
                .contains(QStringLiteral("CaptureController::recentChanged")));

    cap->setIndex(nullptr);
    CaptureController::setProductionRootForTest(QString());
}

void TstSessionAttach::screeningTakesTheIndexWithNoSessionAndNoNull()
{
    // Brief 19 PR 5. Screening reads the device's own capture index and nothing
    // that arrives over the wire, so unlike Memories it needs no session at all
    // - and it must not, because the gallery is reachable before Today is.
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    auto *cap = CaptureController::instance();
    // The production wiring is one-shot for the process, so this test does that
    // shot itself and then names the index it expects, rather than depending on
    // whether an earlier case already spent it.
    cap->ensureProduction();
    FileCaptureIndex idx(tmp.path(), *stubPlatformServices());
    cap->setIndex(&idx);

    ScreeningViewModel screening(nullptr);
    ArtworkSession::attachTo(&screening);
    QCOMPARE(screening.index(), static_cast<ICaptureCatalog *>(&idx));
    QCOMPARE(screening.proposedCount(), 0);
    QCOMPARE(screening.heldBackCount(), 0);

    ArtworkSession::attachTo(static_cast<ScreeningViewModel *>(nullptr));
    QCOMPARE(screening.index(), static_cast<ICaptureCatalog *>(&idx));

    screening.setIndex(nullptr);
    cap->setIndex(nullptr);
    CaptureController::setProductionRootForTest(QString());
}

void TstSessionAttach::aSecondSessionRepointsLeaveByAndTheDeadOneNeverTakesItBack()
{
    LeaveByViewModel leaveBy(nullptr);

    auto *first = new TodayViewModel(nullptr);
    ArtworkSession::attachTo(first);
    auto *firstSession = first->findChild<ArtworkSession *>();
    QVERIFY(firstSession);
    createLeaveByLike(&leaveBy);
    QCOMPARE(leaveBy.tripRepository(), firstSession->tripRepository());

    auto *second = new TodayViewModel(nullptr);
    ArtworkSession::attachTo(second);
    auto *secondSession = second->findChild<ArtworkSession *>();
    QVERIFY(secondSession);
    QVERIFY(secondSession != firstSession);
    QCOMPARE(leaveBy.tripRepository(), secondSession->tripRepository());
    QVERIFY(leaveBy.tripRepository() != firstSession->tripRepository());

    delete first;
    QCOMPARE(leaveBy.tripRepository(), secondSession->tripRepository());

    delete second;
    QCOMPARE(leaveBy.tripRepository(), FixtureRepository::instance());
}

void TstSessionAttach::createAttachesIdleChannelWhenEnvUnset()
{
    SessionInstall::arm(&ServerSession::attachInstalled);
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    auto *session = today->findChild<ArtworkSession *>();
    QVERIFY(session);
    QVERIFY(session->channel());
    QCOMPARE(session->channel()->pollIntervalMs(), 5000);
    QCOMPARE(today->artworkState(), QStringLiteral("idle"));
    today->setArtworkState(QStringLiteral("failed"));
    QCOMPARE(today->artworkState(), QStringLiteral("idle"));
    QVERIFY(today->heroSource().startsWith(QStringLiteral("qrc:")));
    QVERIFY(!today->heroSource().contains(QStringLiteral("http://")));
    QVERIFY(!today->heroSource().contains(QStringLiteral("https://")));
    QVERIFY(!today->heroSource().contains(QStringLiteral(":8091")));
    delete today;
}

void TstSessionAttach::attachToNullIsNoOp()
{
    ArtworkSession::attachTo(static_cast<TodayViewModel *>(nullptr));
}

void TstSessionAttach::bothCreateOrdersHandLeaveByTheOneRepositoryWithAFeed()
{
    SessionInstall::arm(&ServerSession::attachInstalled);
    QQmlEngine engine;

    TodayViewModel *todayFirst = TodayViewModel::create(&engine, nullptr);
    LeaveByViewModel *leaveBySecond = LeaveByViewModel::create(&engine, nullptr);
    ArtworkSession *first = todayFirst->findChild<ArtworkSession *>();
    QVERIFY(first);
    QCOMPARE(leaveBySecond->tripRepository(), first->tripRepository());
    QVERIFY(static_cast<DayTripRepository *>(first->tripRepository())->hasGroupChannel());
    delete leaveBySecond;
    delete todayFirst;

    LeaveByViewModel *leaveByFirst = LeaveByViewModel::create(&engine, nullptr);
    QCOMPARE(leaveByFirst->tripRepository(), FixtureRepository::instance());
    QVERIFY(!FixtureRepository::instance()->groupFeed().has_value());

    TodayViewModel *todaySecond = TodayViewModel::create(&engine, nullptr);
    ArtworkSession *second = todaySecond->findChild<ArtworkSession *>();
    QVERIFY(second);
    QCOMPARE(leaveByFirst->tripRepository(), second->tripRepository());
    QVERIFY(static_cast<DayTripRepository *>(second->tripRepository())->hasGroupChannel());
    delete leaveByFirst;
    delete todaySecond;
}

void TstSessionAttach::bothOrdersLeaveExactlyOneSessionOwnedByToday()
{
    SessionInstall::arm(&ServerSession::attachInstalled);
    QQmlEngine engine;

    TodayViewModel *todayFirst = TodayViewModel::create(&engine, nullptr);
    LeaveByViewModel *leaveBySecond = LeaveByViewModel::create(&engine, nullptr);
    QVERIFY(todayFirst->findChild<ArtworkSession *>());
    QCOMPARE(todayFirst->findChildren<ArtworkSession *>().size(), qsizetype(1));
    QCOMPARE(leaveBySecond->findChildren<ArtworkSession *>().size(), qsizetype(0));
    delete leaveBySecond;
    delete todayFirst;

    LeaveByViewModel *leaveByFirst = LeaveByViewModel::create(&engine, nullptr);
    TodayViewModel *todaySecond = TodayViewModel::create(&engine, nullptr);
    QVERIFY(todaySecond->findChild<ArtworkSession *>());
    QCOMPARE(todaySecond->findChildren<ArtworkSession *>().size(), qsizetype(1));
    QCOMPARE(leaveByFirst->findChildren<ArtworkSession *>().size(), qsizetype(0));
    delete leaveByFirst;
    delete todaySecond;
}

void TstSessionAttach::anIdleSessionKeepsTheLookLockStrings()
{
    qunsetenv("TP_URL");
    SkinController::setLookLock(true);
    SessionInstall::arm(&ServerSession::attachInstalled);
    QQmlEngine engine;

    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    LeaveByViewModel *leaveBy = LeaveByViewModel::create(&engine, nullptr);
    QCOMPARE(leaveBy->tripRepository(),
             today->findChild<ArtworkSession *>()->tripRepository());
    QCOMPARE(leaveBy->leaveBy(), QStringLiteral("3:05"));
    QCOMPARE(leaveBy->clockLine(), QStringLiteral("2:47 ship time"));
    QCOMPARE(leaveBy->groupRows()->rowCount(), 2);
    QVERIFY(leaveBy->hasGroup());

    delete leaveBy;
    delete today;
    SkinController::setLookLock(false);
}

void TstSessionAttach::attachInstalledHandsEachKindOfViewModelTheSessionsRepository()
{
    // The hook SessionInstall arms is one function that picks the attach by the
    // object's own type, so each screen gets the one repository however it is built.
    TodayViewModel today(nullptr);
    ArtworkSession::attachInstalled(&today);
    auto *session = today.findChild<ArtworkSession *>();
    QVERIFY(session);

    LeaveByViewModel leaveBy(nullptr);
    ArtworkSession::attachInstalled(&leaveBy);
    QCOMPARE(leaveBy.tripRepository(), session->tripRepository());

    PortsViewModel ports(nullptr);
    ArtworkSession::attachInstalled(&ports);
    QCOMPARE(ports.tripRepository(), session->tripRepository());

    PackViewModel pack(nullptr);
    ArtworkSession::attachInstalled(&pack);
    QCOMPARE(pack.tripRepository(), session->tripRepository());

    PrepareViewModel prepare(static_cast<QObject *>(nullptr));
    ArtworkSession::attachInstalled(&prepare);
    QCOMPARE(prepare.tripRepository(), session->tripRepository());

    PlanViewModel plan(static_cast<QObject *>(nullptr));
    ArtworkSession::attachInstalled(&plan);
    QCOMPARE(plan.tripRepository(), session->tripRepository());

    MoneyViewModel money(static_cast<QObject *>(nullptr));
    ArtworkSession::attachInstalled(&money);
    QCOMPARE(money.tripRepository(), session->tripRepository());

    FrameViewModel frame(nullptr);
    ArtworkSession::attachInstalled(&frame);
    QCOMPARE(frame.tripRepository(), session->tripRepository());
}

void TstSessionAttach::attachInstalledHandsMemoriesAndScreeningTheIndex()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    auto *cap = CaptureController::instance();
    cap->ensureProduction();
    FileCaptureIndex idx(tmp.path(), *stubPlatformServices());
    cap->setIndex(&idx);

    TodayViewModel today(nullptr);
    ArtworkSession::attachInstalled(&today);

    MemoriesViewModel memories(nullptr);
    ArtworkSession::attachInstalled(&memories);
    QVERIFY(memories.index() != nullptr);

    ScreeningViewModel screening(nullptr);
    ArtworkSession::attachInstalled(&screening);
    QCOMPARE(screening.index(), static_cast<ICaptureCatalog *>(&idx));

    screening.setIndex(nullptr);
    cap->setIndex(nullptr);
    CaptureController::setProductionRootForTest(QString());
}

void TstSessionAttach::attachInstalledIgnoresAnObjectItDoesNotKnow()
{
    QObject stranger;
    ArtworkSession::attachInstalled(&stranger);
    QVERIFY(stranger.children().isEmpty());
}

void TstSessionAttach::planAndMoneyRePointAcrossAttachOrdersAndSessionTeardown()
{
    ArtworkSession::attachTo(static_cast<PlanViewModel *>(nullptr));
    ArtworkSession::attachTo(static_cast<MoneyViewModel *>(nullptr));

    PlanViewModel plan(static_cast<QObject *>(nullptr));
    MoneyViewModel money(static_cast<QObject *>(nullptr));
    ArtworkSession::attachTo(&plan);
    ArtworkSession::attachTo(&money);
    QCOMPARE(plan.tripRepository(), nullptr);
    QCOMPARE(money.tripRepository(), nullptr);

    {
        TodayViewModel today(nullptr);
        ArtworkSession::attachTo(&today);
        auto *session = today.findChild<ArtworkSession *>();
        QVERIFY(session);
        QCOMPARE(plan.tripRepository(), session->tripRepository());
        QCOMPARE(money.tripRepository(), session->tripRepository());
    }

    QCOMPARE(plan.tripRepository(), nullptr);
    QCOMPARE(money.tripRepository(), nullptr);
}

void TstSessionAttach::freshInstancesSurviveQmlGarbageCollectionAndDieWithTheirEngine()
{
    SessionInstall::arm(&ServerSession::attachInstalled);
    QPointer<TodayViewModel> todayPtr;
    QPointer<LeaveByViewModel> leaveByPtr;
    QPointer<ArtworkSession> sessionPtr;
    {
        QQmlEngine engine;
        todayPtr = TodayViewModel::create(&engine, &engine);
        leaveByPtr = LeaveByViewModel::create(&engine, &engine);
        QVERIFY(todayPtr);
        QVERIFY(leaveByPtr);
        QCOMPARE(todayPtr->parent(), &engine);
        QCOMPARE(leaveByPtr->parent(), &engine);
        QCOMPARE(QQmlEngine::objectOwnership(todayPtr), QQmlEngine::CppOwnership);
        QCOMPARE(QQmlEngine::objectOwnership(leaveByPtr), QQmlEngine::CppOwnership);
        sessionPtr = todayPtr->findChild<ArtworkSession *>();
        QVERIFY(sessionPtr);
        engine.collectGarbage();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(todayPtr);
        QVERIFY(leaveByPtr);
        QVERIFY(sessionPtr);
    }
    QVERIFY(!todayPtr);
    QVERIFY(!leaveByPtr);
    QVERIFY(!sessionPtr);
    SessionInstall::arm(nullptr);
}

void TstSessionAttach::lateFaceIndexAndScreeningPropagateToAttachedMemories()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    auto *cap = CaptureController::instance();
    cap->ensureProduction();
    FileCaptureIndex idx(tmp.path(), *stubPlatformServices());
    CaptureIndex *savedIdx = cap->index();
    IFaceIndexer *savedFaces = cap->faceIndex();
    cap->setIndex(&idx);
    cap->setFaceIndex(nullptr);

    MemoriesViewModel::setProductionScreening(nullptr);
    MemoriesViewModel *singleton = MemoriesViewModel::create(nullptr, nullptr);
    QVERIFY(singleton != nullptr);
    QVERIFY(!singleton->shareDayEnabled());

    TodayViewModel today(nullptr);
    ArtworkSession::attachTo(&today);
    ArtworkSession::attachTo(singleton);
    QCOMPARE(singleton->faceIndex(), nullptr);

    FaceIndex lateFaces(tmp.path(), QStringLiteral("usr_late_1"));
    cap->setFaceIndex(&lateFaces);
    QCOMPARE(singleton->faceIndex(), &lateFaces);

    FakeScreenBackend readyBackend;
    readyBackend.isReady = true;
    ScreeningService service(readyBackend);
    QSignalSpy screenSpy(singleton, &MemoriesViewModel::screeningChanged);
    MemoriesViewModel::setProductionScreening(&service);
    QVERIFY(singleton->shareDayEnabled());
    QVERIFY(screenSpy.count() >= 1);

    MemoriesViewModel::setProductionScreening(nullptr);
    singleton->setFaceIndex(nullptr);
    singleton->setIndex(nullptr);
    cap->setFaceIndex(savedFaces);
    cap->setIndex(savedIdx);
    CaptureController::setProductionRootForTest(QString());
}

void TstSessionAttach::approvePersistsTheShareOnTheCaptureLedger()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    CaptureController::setProductionRootForTest(tmp.path());
    auto *cap = CaptureController::instance();
    cap->ensureProduction();
    CaptureIndex *savedIdx = cap->index();
    FileCaptureIndex idx(tmp.path(), *stubPlatformServices());
    cap->setIndex(&idx);

    QDir mediaDir(tmp.path());
    QVERIFY(mediaDir.mkpath(QStringLiteral("media")));
    QFile photo(mediaDir.filePath(QStringLiteral("media/shot.jpg")));
    QVERIFY(photo.open(QIODevice::WriteOnly));
    QCOMPARE(photo.write("jpeg-bytes"), qint64(10));
    photo.close();

    CaptureRecord row;
    row.id = QStringLiteral("shotapprove0001");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.mime = QStringLiteral("image/jpeg");
    row.path = QStringLiteral("media/shot.jpg");
    row.dayDate = QStringLiteral("2026-10-01");
    QVERIFY(idx.append(row));
    QCOMPARE(idx.get(row.id).scopeKind, QStringLiteral("personal"));

    FakeScreenBackend backend;
    backend.isReady = true;
    ScreenReading reading;
    reading.state = ScreenReadingState::Classified;
    backend.reading = reading;
    ScreeningService service(backend);
    FileScreenMedia mediaSource;

    ScreeningViewModel screening(nullptr);
    screening.setService(&service);
    screening.setMedia(&mediaSource);
    screening.setTargetScope(QStringLiteral("trip_escape_01"));
    ArtworkSession::attachTo(&screening);
    QCOMPARE(screening.index(), static_cast<ICaptureCatalog *>(&idx));

    screening.screenAll();
    QCOMPARE(screening.proposedCount(), 1);

    QCOMPARE(screening.approveProposed(), 1);
    const CaptureRecord shared = idx.get(row.id);
    QCOMPARE(shared.scopeKind, QStringLiteral("trip"));
    QCOMPARE(shared.scopeId, QStringLiteral("trip_escape_01"));

    screening.clear();
    QCOMPARE(idx.get(row.id).scopeKind, QStringLiteral("trip"));
    QCOMPARE(idx.get(row.id).scopeId, QStringLiteral("trip_escape_01"));

    QVERIFY(screening.revokeShared(row.id));
    QCOMPARE(idx.get(row.id).scopeKind, QStringLiteral("personal"));
    QVERIFY(idx.get(row.id).scopeId.isEmpty());

    screening.setIndex(nullptr);
    cap->setIndex(savedIdx);
    CaptureController::setProductionRootForTest(QString());
    ScreeningViewModel::setSharePersistHook({});
}

QTEST_MAIN(TstSessionAttach)
#include "tst_session_attach.moc"
