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

QTEST_MAIN(TstMemoriesReview)
#include "tst_memories_review.moc"
