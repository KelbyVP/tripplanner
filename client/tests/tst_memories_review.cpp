#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDateTime>
#include <QFile>
#include <QTimeZone>

#include "fake/FakeCaptureIndex.h"
#include "memories/MemoriesViewModel.h"

class TstMemoriesReview : public QObject
{
    Q_OBJECT

private slots:
    void confirmTrashThenRestore();
    void refreshPurgesExpired();
    void fileUrlRejectsNonFile();
    void trashOpenBindsTrashItems();
    void restoreActsOnATrashRow();
    void detailPaintsSelectedSourceOrPoster();
    void memoriesPageHostsCaptureBarNotASecondStack();
};

void TstMemoriesReview::confirmTrashThenRestore()
{
    FakeCaptureIndex fake;
    CaptureRecord row;
    row.id = QStringLiteral("a");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.dayDate = QStringLiteral("2026-10-01");
    fake.append(row);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("a"));
    vm.confirmTrashSelected();
    QCOMPARE(vm.count(), 0);
    QCOMPARE(vm.trashCount(), 1);
    vm.openTrash();
    QVERIFY(vm.trashOpen());
    vm.select(QStringLiteral("a"));
    vm.restoreSelected();
    QCOMPARE(vm.count(), 1);
}

void TstMemoriesReview::refreshPurgesExpired()
{
    FakeCaptureIndex fake;
    CaptureRecord row;
    row.id = QStringLiteral("a");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.dayDate = QStringLiteral("2026-10-01");
    fake.append(row);
    const QDateTime now(QDate(2026, 10, 1), QTime(12, 0), QTimeZone::UTC);
    fake.setNowForTest(now);
    fake.confirmTrash(QStringLiteral("a"));
    fake.setNowForTest(now.addDays(8));
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.refresh();
    QCOMPARE(vm.count(), 0);
    QCOMPARE(vm.trashCount(), 0);
    QCOMPARE(fake.tombstones().size(), 1);
}

void TstMemoriesReview::fileUrlRejectsNonFile()
{
    FakeCaptureIndex fake;
    fake.root = QStringLiteral("/tmp");
    CaptureRecord row;
    row.id = QStringLiteral("a");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("app_capture");
    row.path = QStringLiteral("2026-10-01/a.jpg");
    row.dayDate = QStringLiteral("2026-10-01");
    fake.append(row);
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&fake);
    vm.select(QStringLiteral("a"));
    QVERIFY(vm.selectedSource().startsWith(QLatin1String("file:"))
            || vm.selectedSource().isEmpty());
    QVERIFY(!vm.selectedSource().startsWith(QLatin1String("http")));
}

void TstMemoriesReview::trashOpenBindsTrashItems()
{
    QFile screen(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/qml/MemoriesScreen.qml"));
    QVERIFY(screen.open(QIODevice::ReadOnly));
    const QByteArray qml = screen.readAll();
    QVERIFY2(qml.contains("Memories.trashItems"),
             "when trashOpen the list must bind trashItems, not items");
    QVERIFY2(qml.contains("Memories.closeTrash()"),
             "closeTrash must be reachable from QML");
}

void TstMemoriesReview::restoreActsOnATrashRow()
{
    QFile detail(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/app/qml/components/MemoryDetail.qml"));
    QVERIFY(detail.open(QIODevice::ReadOnly));
    const QByteArray qml = detail.readAll();
    const int at = qml.indexOf("Memories.restoreLabel");
    QVERIFY(at >= 0);
    const int clicked = qml.indexOf("restoreSelected()", at);
    QVERIFY(clicked > at);
    const QByteArray block = qml.mid(at - 120, clicked - (at - 120));
    QVERIFY2(!block.contains("visible: Memories.trashOpen"),
             "restore on trashOpen shows on a visible row, not a trash row");
    QVERIFY2(block.contains("Memories.trashLeaveLine"),
             "restore must follow a trash row");
}

void TstMemoriesReview::detailPaintsSelectedSourceOrPoster()
{
    // TP-21 §5.4: photo binds Image to fileUrl; video to posterUrl. The VM
    // already exposes selectedSource/selectedPoster; the detail must paint them.
    QFile detail(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/app/qml/components/MemoryDetail.qml"));
    QVERIFY(detail.open(QIODevice::ReadOnly));
    const QByteArray qml = detail.readAll();
    QVERIFY2(qml.contains("Image"), "MemoryDetail must paint media with Image");
    QVERIFY2(qml.contains("Memories.selectedSource")
                 || qml.contains("Memories.selectedPoster"),
             "Image must bind selectedSource and/or selectedPoster");
    QVERIFY2(!qml.contains("MediaPlayer") && !qml.contains("VideoOutput")
                 && !qml.contains("QtMultimedia"),
             "Memories detail must not pull Qt Multimedia");
}

void TstMemoriesReview::memoriesPageHostsCaptureBarNotASecondStack()
{
    // TP-21 §5.1: Memories reaches Brief 15 Capture via the one CaptureBar /
    // CaptureScreen host — never a second shutter stack under Memories.
    QFile frame(QStringLiteral(TP_REPO_ROOT)
                + QStringLiteral("/app/qml/AppFrame.qml"));
    QVERIFY(frame.open(QIODevice::ReadOnly));
    const QByteArray qml = frame.readAll();
    const int memoriesPage = qml.indexOf("id: memoriesPage");
    QVERIFY(memoriesPage >= 0);
    const int nextComponent = qml.indexOf("Component {", memoriesPage + 1);
    const QByteArray block = qml.mid(memoriesPage,
                                     (nextComponent > memoriesPage ? nextComponent
                                                                   : qml.size())
                                         - memoriesPage);
    QVERIFY2(block.contains("CaptureBar"),
             "memoriesPage must host CaptureBar so photo/video/talk is reachable");
    QVERIFY2(block.contains("Platform.hasCamera"),
             "CaptureBar on Memories stays phone-capability gated like Today");
    QVERIFY2(!block.contains("CameraView"),
             "CameraView stays the shell overlay, not a Memories-owned stack");
    QVERIFY2(block.contains("Memories.refresh()"),
             "a take from Memories must refresh the list when Capture changes");
}

QTEST_MAIN(TstMemoriesReview)
#include "tst_memories_review.moc"
