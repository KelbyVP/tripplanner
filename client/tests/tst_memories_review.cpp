#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDateTime>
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

QTEST_MAIN(TstMemoriesReview)
#include "tst_memories_review.moc"
