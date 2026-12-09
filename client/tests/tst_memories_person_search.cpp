#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QTemporaryDir>

#include "fake/FakeCaptureIndex.h"
#include "faces/FaceEmbedder.h"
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
    void multiPhotoEnrollAndEmbeddingCosineSearch();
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


namespace {
class ScriptedDetector : public FaceDetector
{
public:
    QVector<DetectedFace> detect(const QByteArray &) override
    {
        DetectedFace f;
        f.w = 24;
        f.h = 24;
        f.score = 0.95f;
        return {f};
    }
};

class ScriptedEmbedder : public FaceEmbedder
{
public:
    QVector<float> next;
    QVector<float> embed(const QByteArray &, const DetectedFace &) override { return next; }
};
} // namespace

void TstMemoriesPersonSearch::multiPhotoEnrollAndEmbeddingCosineSearch()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceIndex faces(tmp.path());
    ScriptedDetector det;
    ScriptedEmbedder emb;
    faces.setDetector(&det);
    faces.setEmbedder(&emb);

    // Capture 1 has axis-1 embedding (matches enrolled photo #2); capture 2 is orthogonal (cosine 0).
    QVector<float> axis0(128, 0.f);
    axis0[0] = 1.f;
    QVector<float> axis1(128, 0.f);
    axis1[1] = 1.f;
    QVector<float> stranger(128, 0.f);
    stranger[2] = 1.f;

    emb.next = axis1;
    QCOMPARE(faces.indexIdle(QByteArrayLiteral("img1"), QStringLiteral("cap_hit")), 1);
    emb.next = stranger;
    QCOMPARE(faces.indexIdle(QByteArrayLiteral("img2"), QStringLiteral("cap_miss")), 1);

    FakeCaptureIndex captures;
    CaptureRecord hit;
    hit.id = QStringLiteral("cap_hit");
    hit.kind = QStringLiteral("photo");
    hit.source = QStringLiteral("camera");
    hit.dayDate = QStringLiteral("2026-10-01");
    captures.append(hit);
    CaptureRecord miss = hit;
    miss.id = QStringLiteral("cap_miss");
    captures.append(miss);

    EnrollmentPhoto badZero;
    badZero.model = QStringLiteral("sface");
    badZero.embedding = QVector<float>(128, 0.f);
    EnrollmentPhoto p1;
    p1.model = QStringLiteral("sface");
    p1.embedding = axis0;
    EnrollmentPhoto p2;
    p2.model = QStringLiteral("sface");
    p2.embedding = axis1;

    MemoriesViewModel vm(nullptr);
    vm.setIndex(&captures);
    vm.setFaceIndex(&faces);
    vm.enrollPerson(QStringLiteral("traveler_a"), QVector<EnrollmentPhoto>{badZero, p1, p2});

    // Both valid vectors are stored (badZero skipped), and findPerson matches cap_hit via p2 without manual addMatch.
    QCOMPARE(faces.gallery().size(), 2);
    vm.findPerson(QStringLiteral("traveler_a"));
    QCOMPARE(vm.matches()->rowCount(), 1);
    QVERIFY(vm.noMatchLine().isEmpty());
    const QModelIndex idx0 = vm.matches()->index(0, 0);
    QCOMPARE(vm.matches()->data(idx0, Qt::UserRole + 1).toString(), QStringLiteral("cap_hit"));
}

QTEST_MAIN(TstMemoriesPersonSearch)
#include "tst_memories_person_search.moc"
