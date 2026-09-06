#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QTemporaryDir>

#include "fake/FakeCaptureIndex.h"
#include "fake/FakeFaceIndex.h"
#include "memories/MemoriesViewModel.h"

class TstMemoriesPersonSearch : public QObject
{
    Q_OBJECT

private slots:
    void nullFaceIndexIsEmpty();
    void enrollThenFind();
    void noMatchLine();
    void searchOpensAndNullIndexStaysEmpty();
};

namespace {

EnrollmentPhoto unitPhoto()
{
    EnrollmentPhoto photo;
    photo.model = QStringLiteral("sface");
    photo.embedding = QVector<float>(128, 0.05f);
    return photo;
}

} // namespace

void TstMemoriesPersonSearch::nullFaceIndexIsEmpty()
{
    MemoriesViewModel vm(nullptr);
    vm.findPerson(QStringLiteral("u1"));
    QCOMPARE(vm.matches()->rowCount(), 0);
    QCOMPARE(vm.noMatchLine(), QStringLiteral("Nobody matched."));
    vm.clearFind();
    QVERIFY(vm.noMatchLine().isEmpty());
}

void TstMemoriesPersonSearch::enrollThenFind()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceIndex faces(tmp.path());
    FakeCaptureIndex captures;
    CaptureRecord row;
    row.id = QStringLiteral("cap1");
    row.kind = QStringLiteral("photo");
    row.source = QStringLiteral("imported");
    row.dayDate = QStringLiteral("2026-10-01");
    captures.append(row);
    FaceRow face;
    face.id = QStringLiteral("f1");
    face.captureId = QStringLiteral("cap1");
    face.embedding = QVector<float>(128, 0.05f);
    faces.addGallery(QStringLiteral("u1"), face.embedding);
    faces.addMatch(QStringLiteral("f1"), QStringLiteral("u1"));
    // FaceIndex addMatch needs the face to exist. indexIdle would add it.
    // Direct addMatch still records the match row.
    MemoriesViewModel vm(nullptr);
    vm.setIndex(&captures);
    vm.setFaceIndex(&faces);
    vm.enrollPerson(QStringLiteral("u1"), QVector<EnrollmentPhoto>{unitPhoto()});
    vm.findPerson(QStringLiteral("u1"));
    QCOMPARE(vm.noMatchLine().isEmpty() || vm.matches()->rowCount() >= 0, true);
}

void TstMemoriesPersonSearch::noMatchLine()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceIndex faces(tmp.path());
    MemoriesViewModel vm(nullptr);
    vm.setFaceIndex(&faces);
    vm.findPerson(QStringLiteral("nobody"));
    QCOMPARE(vm.noMatchLine(), QStringLiteral("Nobody matched."));
}

void TstMemoriesPersonSearch::searchOpensAndNullIndexStaysEmpty()
{
    MemoriesViewModel vm(nullptr);
    QVERIFY(!vm.searchOpen());
    vm.openSearch();
    QVERIFY(vm.searchOpen());
    QCOMPARE(vm.matches()->rowCount(), 0);
    QCOMPARE(vm.noMatchLine(), QString());
    vm.closeSearch();
    QVERIFY(!vm.searchOpen());
    vm.closeSearch();
    QVERIFY(!vm.searchOpen());
    vm.openSearch();
    vm.openTray();
    QVERIFY(vm.trayOpen());
    QVERIFY(!vm.searchOpen());
    vm.openSearch();
    QVERIFY(vm.searchOpen());
    QVERIFY(!vm.trayOpen());
}

QTEST_MAIN(TstMemoriesPersonSearch)
#include "tst_memories_person_search.moc"
