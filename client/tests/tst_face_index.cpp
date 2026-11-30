// Brief 15 PR 6. Per-scope faces/index.json, idle-only, no face_signature.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUuid>

#include "JsonFileStore.h"
#include "capture/CaptureController.h"
#include "support/FakeCaptureSources.h"
#include "capture/CaptureClock.h"
#include "faces/FaceIndex.h"
#include "faces/FaceSignature.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakeFaceBackend.h"
#include "fake/FakePlatformServices.h"

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

QByteArray readRaw(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QJsonObject readJson(const QString &path)
{
    return QJsonDocument::fromJson(readRaw(path)).object();
}

QVector<float> axis(int i)
{
    QVector<float> v(128, 0.f);
    v[i] = 1.f;
    return v;
}

bool isUuid(const QString &id)
{
    return !QUuid::fromString(id).isNull();
}

struct Harness {
    QTemporaryDir tmp;
    FakePlatformServices platform;
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    CaptureController cap{nullptr};

    Harness()
    {
        cap.setIndex(&index);
        cap.setPlatform(&platform);
        cap.setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));
        index.root = QDir(tmp.path()).filePath(QStringLiteral("captures"));
        cap.setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
        cap.setSources(&media, &clock, &location, &storage);
        DayIdentityRow day;
        day.date = QDate(2026, 9, 28);
        day.id = QStringLiteral("day_02");
        day.segmentTimeOffsetMin = 0;
        cap.setDayStamp(dayStampFrom(&day));
    }
};

} // namespace

class TstFaceIndex : public QObject
{
    Q_OBJECT

private slots:
    void versionOneDocumentHigherVersionRefuses();
    void rowsCarryStableUuid();
    void twoScopesTwoFilesNoCrossRead();
    void documentHasNoFaceSignatureKey();
    void galleryScoresAndDoesNotWriteSignature();
    void galleryScoreIsPerUser();
    void scopeScoreHonorsModelMismatch();
    void atomicWriteUsesJsonFileStore();
    void takeDoesNotCallDetectorThenIdleDoes();
    void secondIdlePassDoesNotDuplicateCapture();
    void indexVisibleSkipsKnownIdBeforeOpen();
    void indexVisibleOpensBytesForNewId();
    void indexVisibleZeroFaceSkipsSecondOpen();
    void indexIdleKnownIdDoesNotDetect();
};

void TstFaceIndex::versionOneDocumentHigherVersionRefuses()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 10;
    box.h = 10;
    det.next = {box};
    idx.setDetector(&det);
    QCOMPARE(idx.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap-1")), 1);

    const QByteArray raw = readRaw(idx.path());
    const int versionAt = raw.indexOf("\"version\"");
    QVERIFY(versionAt >= 0);
    QVERIFY(versionAt < raw.indexOf("\"faces\""));
    QVERIFY(versionAt < raw.indexOf("\"matches\""));
    QVERIFY(versionAt < raw.indexOf("\"gallery\""));
    QCOMPARE(readJson(idx.path()).value(QStringLiteral("version")).toInt(), 1);

    QJsonObject body = readJson(idx.path());
    body.insert(QStringLiteral("version"), 2);
    QVERIFY(QFile(idx.path()).remove());
    QVERIFY(JsonFileStore::write(idx.path(), body));

    FaceIndex loaded(tmp.path(), QStringLiteral("scope-a"));
    QVERIFY(loaded.faces().isEmpty());
    QVERIFY(!loaded.refuseReason().isEmpty());
    QCOMPARE(loaded.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap-2")), 0);
    loaded.addMatch(QStringLiteral("f"), QStringLiteral("u"));
    loaded.addGallery(QStringLiteral("u"), axis(0));
    QVERIFY(loaded.matches().isEmpty());
    QVERIFY(loaded.gallery().isEmpty());
    QCOMPARE(readJson(idx.path()).value(QStringLiteral("version")).toInt(), 2);
}

void TstFaceIndex::rowsCarryStableUuid()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 8;
    box.h = 8;
    det.next = {box};
    FakeFaceEmbedder emb;
    emb.next = axis(0);
    idx.setDetector(&det);
    idx.setEmbedder(&emb);
    QVERIFY(idx.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap-1")) > 0);
    idx.addMatch(idx.faces().at(0).id, QStringLiteral("user-1"));
    idx.addGallery(QStringLiteral("user-1"), axis(0));

    QCOMPARE(idx.faces().size(), 1);
    QCOMPARE(idx.matches().size(), 1);
    QCOMPARE(idx.gallery().size(), 1);
    QVERIFY(isUuid(idx.faces().at(0).id));
    QVERIFY(isUuid(idx.matches().at(0).id));
    QVERIFY(isUuid(idx.gallery().at(0).id));
    const QString faceId = idx.faces().at(0).id;
    const QString matchId = idx.matches().at(0).id;
    const QString galleryId = idx.gallery().at(0).id;

    FaceIndex loaded(tmp.path(), QStringLiteral("scope-a"));
    QCOMPARE(loaded.faces().at(0).id, faceId);
    QCOMPARE(loaded.matches().at(0).id, matchId);
    QCOMPARE(loaded.gallery().at(0).id, galleryId);
}

void TstFaceIndex::twoScopesTwoFilesNoCrossRead()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex a(tmp.path(), QStringLiteral("scope-a"));
    FaceIndex b(tmp.path(), QStringLiteral("scope-b"));
    FakeFaceDetector detA;
    FakeFaceDetector detB;
    DetectedFace box;
    box.w = 4;
    box.h = 4;
    detA.next = {box};
    detB.next = {box};
    a.setDetector(&detA);
    b.setDetector(&detB);
    a.indexIdle(QByteArrayLiteral("a"), QStringLiteral("cap-a"));
    b.indexIdle(QByteArrayLiteral("b"), QStringLiteral("cap-b"));
    a.addMatch(a.faces().at(0).id, QStringLiteral("user-a"));
    b.addMatch(b.faces().at(0).id, QStringLiteral("user-b"));

    QVERIFY(a.path() != b.path());
    QVERIFY(QDir::fromNativeSeparators(a.path()).contains(
        QStringLiteral("/faces/scope-a/index.json")));
    QVERIFY(QDir::fromNativeSeparators(b.path()).contains(
        QStringLiteral("/faces/scope-b/index.json")));
    QVERIFY(!QDir::fromNativeSeparators(a.path()).endsWith(
        QStringLiteral("/faces/index.json")));
    QCOMPARE(a.faces().size(), 1);
    QCOMPARE(b.faces().size(), 1);
    QCOMPARE(a.faces().at(0).captureId, QStringLiteral("cap-a"));
    QCOMPARE(b.faces().at(0).captureId, QStringLiteral("cap-b"));
    QCOMPARE(a.matches().at(0).userId, QStringLiteral("user-a"));
    QCOMPARE(b.matches().at(0).userId, QStringLiteral("user-b"));
    bool aSeesB = false;
    for (const FaceMatchRow &row : a.matches()) {
        if (row.userId == QLatin1String("user-b"))
            aSeesB = true;
    }
    QCOMPARE(aSeesB, false);
}

void TstFaceIndex::documentHasNoFaceSignatureKey()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 2;
    box.h = 2;
    det.next = {box};
    idx.setDetector(&det);
    idx.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap-1"));
    idx.addGallery(QStringLiteral("user-1"), axis(3));
    const QByteArray raw = readRaw(idx.path());
    QVERIFY(!raw.contains("face_signature"));
    QVERIFY(!readJson(idx.path()).contains(QStringLiteral("face_signature")));
}

void TstFaceIndex::galleryScoresAndDoesNotWriteSignature()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    EnrollmentPhoto p;
    p.embedding = axis(0);
    p.model = QStringLiteral("sface");
    FaceSignature sig = FaceSignature::compute(p);
    const QByteArray before = sig.toJson();
    const float without = idx.bestCosine(axis(1), sig, QStringLiteral("user-1"),
                                         QStringLiteral("sface"));
    idx.addGallery(QStringLiteral("user-1"), axis(1));
    const float with = idx.bestCosine(axis(1), sig, QStringLiteral("user-1"),
                                      QStringLiteral("sface"));
    QVERIFY(with > without);
    QVERIFY(with > 0.99f);
    QCOMPARE(sig.toJson(), before);
    QCOMPARE(sig.vectorCount(), 1);
}

void TstFaceIndex::galleryScoreIsPerUser()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    EnrollmentPhoto p;
    p.embedding = axis(0);
    p.model = QStringLiteral("sface");
    const FaceSignature sig = FaceSignature::compute(p);
    idx.addGallery(QStringLiteral("user-b"), axis(1));
    const float forA = idx.bestCosine(axis(1), sig, QStringLiteral("user-a"),
                                      QStringLiteral("sface"));
    const float forB = idx.bestCosine(axis(1), sig, QStringLiteral("user-b"),
                                      QStringLiteral("sface"));
    QVERIFY(forB > forA);
    QVERIFY(forB > 0.99f);
    QVERIFY(forA < 0.2f);
}

void TstFaceIndex::scopeScoreHonorsModelMismatch()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    EnrollmentPhoto p;
    p.embedding = axis(0);
    p.model = QStringLiteral("sface");
    const FaceSignature sig = FaceSignature::compute(p);
    const float ok = idx.bestCosine(axis(0), sig, QStringLiteral("user-1"),
                                    QStringLiteral("sface"));
    const float mismatch = idx.bestCosine(axis(0), sig, QStringLiteral("user-1"),
                                          QStringLiteral("other"));
    QVERIFY(ok > 0.99f);
    QCOMPARE(mismatch, -1.f);
    idx.addGallery(QStringLiteral("user-1"), axis(0));
    const float mismatchGallery = idx.bestCosine(axis(0), sig,
                                                 QStringLiteral("user-1"),
                                                 QStringLiteral("other"));
    QVERIFY(mismatchGallery > 0.99f);
}

void TstFaceIndex::atomicWriteUsesJsonFileStore()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/faces/FaceIndex.cpp"));
    QVERIFY2(!cpp.isEmpty(), "FaceIndex.cpp is missing");
    QVERIFY2(cpp.contains("JsonFileStore::write"),
             "FaceIndex must write through JsonFileStore");
    QVERIFY2(cpp.contains("tempPathFor") || cpp.contains("writeBytes")
                 || cpp.contains("JsonFileStore::write("),
             "atomic write is tmp-then-rename");

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 1;
    box.h = 1;
    det.next = {box};
    idx.setDetector(&det);
    idx.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap-1"));
    QVERIFY(QFileInfo::exists(idx.path()));
    QVERIFY(!QFileInfo::exists(JsonFileStore::tempPathFor(idx.path())));

    FaceIndex emptyRoot(QString(), QStringLiteral("scope-a"));
    QVERIFY(emptyRoot.path().isEmpty());
    QCOMPARE(emptyRoot.indexIdle(QByteArrayLiteral("x"), QStringLiteral("c")), 0);
    emptyRoot.addMatch(QStringLiteral("f"), QStringLiteral("u"));
    emptyRoot.addGallery(QStringLiteral("u"), axis(0));
    QVERIFY(emptyRoot.faces().isEmpty());

    QTemporaryDir corrupt;
    QVERIFY(corrupt.isValid());
    const QString badPath = QDir(corrupt.path()).filePath(
        QStringLiteral("faces/scope-c/index.json"));
    QVERIFY(QDir().mkpath(QFileInfo(badPath).absolutePath()));
    QFile bad(badPath);
    QVERIFY(bad.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QVERIFY(bad.write("{ not json") > 0);
    bad.close();
    FaceIndex broken(corrupt.path(), QStringLiteral("scope-c"));
    QVERIFY(broken.faces().isEmpty());
    QVERIFY(!broken.refuseReason().isEmpty());
    QCOMPARE(broken.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap")), 0);
}

void TstFaceIndex::takeDoesNotCallDetectorThenIdleDoes()
{
    Harness h;
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 12;
    box.h = 12;
    det.next = {box};
    FaceIndex idx(h.tmp.path(), QStringLiteral("scope-a"));
    idx.setDetector(&det);
    h.cap.setFaceIndex(&idx);

    QCOMPARE(det.calls, 0);
    h.cap.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(det.calls, 0);

    const QByteArray ctrl = readRepo(QStringLiteral("client/capture/CaptureSession.cpp"));
    const int commitAt = ctrl.indexOf("commitTake");
    QVERIFY(commitAt >= 0);
    const int nextFn = ctrl.indexOf("\nvoid CaptureSession::", commitAt + 10);
    const QByteArray commitBody = ctrl.mid(commitAt, nextFn - commitAt);
    QVERIFY2(!commitBody.contains("indexIdle"), "commitTake must not call indexIdle");
    QVERIFY2(!commitBody.contains("indexVisible"), "commitTake must not call indexVisible");
    QVERIFY2(!commitBody.contains("m_faceIndex"), "commitTake must not touch FaceIndex");
    QVERIFY2(!commitBody.contains("detect("), "commitTake must not call detect");

    h.cap.indexIdle();
    QVERIFY(det.calls > 0);
    QCOMPARE(idx.faces().size(), det.calls);

    FaceIndex bare(h.tmp.path(), QStringLiteral("scope-bare"));
    QCOMPARE(bare.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap")), 0);
    FakeFaceDetector emptyDet;
    bare.setDetector(&emptyDet);
    QCOMPARE(bare.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap")), 0);
    QCOMPARE(emptyDet.calls, 1);

    FaceIndex noScope(h.tmp.path(), QString());
    QVERIFY(noScope.path().isEmpty());
    QCOMPARE(noScope.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap")), 0);

    h.cap.startVoice();
    h.cap.stopVoice();
    const int afterVoice = det.calls;
    h.cap.indexIdle();
    QCOMPARE(det.calls, afterVoice);

    h.cap.startVideo();
    h.cap.stopVideo();
    const int afterVideo = det.calls;
    h.cap.indexIdle();
    QVERIFY(det.calls > afterVideo);

    CaptureController nulls(nullptr);
    nulls.indexIdle();
    nulls.setFaceIndex(&idx);
    nulls.indexIdle();
    FakeCaptureIndex missing;
    CaptureRecord ghost;
    ghost.id = QStringLiteral("ghost");
    ghost.kind = QStringLiteral("photo");
    ghost.path = QStringLiteral("no-such.jpg");
    ghost.reviewState = QStringLiteral("kept");
    missing.append(ghost);
    CaptureRecord blankVideo;
    blankVideo.id = QStringLiteral("blank-v");
    blankVideo.kind = QStringLiteral("video");
    blankVideo.reviewState = QStringLiteral("kept");
    missing.append(blankVideo);
    nulls.setIndex(&missing);
    nulls.setMediaRoot(QDir(h.tmp.path()).filePath(QStringLiteral("captures")));
    nulls.indexIdle();
}

void TstFaceIndex::secondIdlePassDoesNotDuplicateCapture()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 6;
    box.h = 6;
    det.next = {box};
    idx.setDetector(&det);
    QCOMPARE(idx.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap-1")), 1);
    QCOMPARE(idx.faces().size(), 1);
    const QString id = idx.faces().at(0).id;
    QCOMPARE(idx.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap-1")), 0);
    QCOMPARE(idx.faces().size(), 1);
    QCOMPARE(idx.faces().at(0).id, id);
    QCOMPARE(det.calls, 1);
}

class CountingFaceIndex : public FaceIndex
{
public:
    using FaceIndex::FaceIndex;
    mutable int opens{0};
    mutable QStringList opened;

protected:
    QByteArray openBytes(const QString &absolutePath) const override
    {
        ++opens;
        opened.append(absolutePath);
        return FaceIndex::openBytes(absolutePath);
    }
};

void TstFaceIndex::indexVisibleSkipsKnownIdBeforeOpen()
{
    Harness h;
    CountingFaceIndex idx(h.tmp.path(), QStringLiteral("scope-a"));
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 8;
    box.h = 8;
    det.next = {box};
    idx.setDetector(&det);
    h.cap.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 1);
    QCOMPARE(det.calls, 0);

    const QString root = QDir(h.tmp.path()).filePath(QStringLiteral("captures"));
    QCOMPARE(idx.indexVisible(&h.index, root), 1);
    QCOMPARE(idx.opens, 1);
    QCOMPARE(det.calls, 1);

    idx.opens = 0;
    idx.opened.clear();
    QCOMPARE(idx.indexVisible(&h.index, root), 0);
    QCOMPARE(idx.opens, 0);
    QCOMPARE(det.calls, 1);
    QVERIFY(idx.knowsCapture(h.index.listVisible().at(0).id));
}

void TstFaceIndex::indexVisibleOpensBytesForNewId()
{
    Harness h;
    CountingFaceIndex idx(h.tmp.path(), QStringLiteral("scope-a"));
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 8;
    box.h = 8;
    det.next = {box};
    idx.setDetector(&det);
    h.cap.takePhoto();
    h.cap.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 2);
    const QString root = QDir(h.tmp.path()).filePath(QStringLiteral("captures"));
    QCOMPARE(idx.indexVisible(&h.index, root), 2);
    QCOMPARE(idx.opens, 2);
    QCOMPARE(det.calls, 2);

    idx.opens = 0;
    h.cap.takePhoto();
    QCOMPARE(idx.indexVisible(&h.index, root), 1);
    QCOMPARE(idx.opens, 1);
    QCOMPARE(det.calls, 3);
}

void TstFaceIndex::indexVisibleZeroFaceSkipsSecondOpen()
{
    Harness h;
    CountingFaceIndex idx(h.tmp.path(), QStringLiteral("scope-a"));
    FakeFaceDetector det;
    idx.setDetector(&det);
    h.cap.takePhoto();
    QCOMPARE(h.index.listVisible().size(), 1);
    const QString root = QDir(h.tmp.path()).filePath(QStringLiteral("captures"));
    QCOMPARE(idx.indexVisible(&h.index, root), 0);
    QCOMPARE(idx.opens, 1);
    QCOMPARE(det.calls, 1);
    QVERIFY(idx.faces().isEmpty());
    QVERIFY(idx.knowsCapture(h.index.listVisible().at(0).id));

    idx.opens = 0;
    QCOMPARE(idx.indexVisible(&h.index, root), 0);
    QCOMPARE(idx.opens, 0);
    QCOMPARE(det.calls, 1);
}

void TstFaceIndex::indexIdleKnownIdDoesNotDetect()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 4;
    box.h = 4;
    det.next = {box};
    idx.setDetector(&det);
    QCOMPARE(idx.indexIdle(QByteArrayLiteral("img"), QStringLiteral("cap-1")), 1);
    QCOMPARE(det.calls, 1);
    QCOMPARE(idx.indexIdle(QByteArrayLiteral("should-not-open"), QStringLiteral("cap-1")), 0);
    QCOMPARE(det.calls, 1);
}

QTEST_MAIN(TstFaceIndex)
#include "tst_face_index.moc"
