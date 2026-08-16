// Per-scope face index. Idle-only detect. No ONNX.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QImage>
#include <QTemporaryDir>

#include "EnrollmentPhoto.h"
#include "FaceIndex.h"
#include "FaceSignature.h"
#include "FakeFaceBackend.h"

class TstFaceIndex : public QObject
{
    Q_OBJECT

private slots:
    void versionIsFirstKey();
    void refusesHigherVersion();
    void uuidOnEveryRowAndStableAcrossSaveLoad();
    void writtenJsonHasNoFaceSignatureKey();
    void oneIndexPerScopeSearchDoesNotCross();
    void noSyncExportBackupMergeApi();
    void confirmMatchDoesNotMutateSignature();
    void galleryParticipatesInScoringInsideScopeOnly();
    void idleRuleDetectorStaysZeroOnWritePath();
    void indexAtIdleIsTheOnlyDetectorIncrement();
    void atomicWriteLeavesNoTmp();
    void missingFileLoadsEmpty();
    void corruptFileRefusesAndKeepsLastGood();
    void missingPendingFileIsKept();
    void pendingSurvivesSaveLoad();
    void leftoverKeysSurviveSaveLoad();
    void defaultRootIsAppDataFaces();
    void notifyPendingIgnoresEmpty();
    void confirmMatchRefusesUnknownFace();
    void confirmMatchIsIdempotent();
    void scoreRefusesWrongDim();
    void modelMismatchSkipsGlobalAndGallery();
    void gallerySkippedWhenRowModelDiffers();
    void indexAtIdleWithoutBackendIsNoop();
    void alreadyIndexedMediaIsNotDetectedAgain();
    void refusesVersionZero();
    void unreadableIndexFails();
    void saveFailsWhenParentIsAFile();
    void nullImagePendingDoesNotDetect();
    void emptyEmbedDropsFace();
    void assignsIdWhenRowOmitsIt();
    void notifyPendingDedupesMediaId();
    void outOfBoundsBoxStillEmbeds();
    void saveFailsWhenTmpIsADirectory();
    void scoreOrdersTwoPeople();
};

namespace {

const QByteArray kPng = QByteArray::fromBase64(
    "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==");

QString writePng(const QString &dir, const QString &name)
{
    QDir().mkpath(dir);
    const QString path = QDir(dir).filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return {};
    f.write(kPng);
    return path;
}

QJsonObject readJson(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

void writeJson(const QString &path, const QJsonObject &obj)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

DetectedFace fullBox()
{
    DetectedFace b;
    b.x = 0;
    b.y = 0;
    b.w = 1;
    b.h = 1;
    b.score = 0.9f;
    return b;
}

FaceSignature jillSig()
{
    FakeFaceEmbedder emb;
    emb.queue.append(FakeFaceEmbedder::unit(0));
    EnrollmentPhoto photo;
    photo.image = QImage(8, 8, QImage::Format_RGB888);
    photo.image.fill(Qt::white);
    return FaceSignature::compute({photo}, emb);
}

} // namespace

void TstFaceIndex::versionIsFirstKey()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    QVERIFY(idx.save());
    QFile f(idx.filePath());
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray raw = f.readAll();
    const int brace = raw.indexOf('{');
    QVERIFY(brace >= 0);
    QVERIFY(raw.mid(brace).startsWith("{\"version\":"));
    QCOMPARE(idx.version(), 1);
}

void TstFaceIndex::refusesHigherVersion()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    writeJson(idx.filePath(), QJsonObject{{QStringLiteral("version"), 2}});
    QVERIFY(!idx.load());
    QVERIFY(idx.loadError().contains(QStringLiteral("version")));
}

void TstFaceIndex::uuidOnEveryRowAndStableAcrossSaveLoad()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    const QString png = writePng(tmp.path(), QStringLiteral("a.png"));
    idx.notifyPending(QStringLiteral("media-1"), png);
    idx.indexAtIdle();
    QVERIFY(!idx.faces().isEmpty());
    QVERIFY(idx.confirmMatch(idx.faces().at(0).id, QStringLiteral("user-jill")));
    const QString faceId = idx.faces().at(0).id;
    const QString matchId = idx.matches().at(0).id;
    const QString galId = idx.gallery().at(0).id;
    QVERIFY(!faceId.isEmpty());
    QVERIFY(!matchId.isEmpty());
    QVERIFY(!galId.isEmpty());

    FaceIndex again(tmp.path(), QStringLiteral("scope-a"));
    QVERIFY(again.load());
    QCOMPARE(again.faces().at(0).id, faceId);
    QCOMPARE(again.matches().at(0).id, matchId);
    QCOMPARE(again.gallery().at(0).id, galId);
}

void TstFaceIndex::writtenJsonHasNoFaceSignatureKey()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    QVERIFY(idx.save());
    const QJsonObject obj = readJson(idx.filePath());
    QVERIFY(!obj.contains(QStringLiteral("face_signature")));
    QVERIFY(obj.contains(QStringLiteral("faces")));
    QVERIFY(obj.contains(QStringLiteral("matches")));
    QVERIFY(obj.contains(QStringLiteral("gallery")));
}

void TstFaceIndex::oneIndexPerScopeSearchDoesNotCross()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector detA;
    detA.next.append(fullBox());
    FakeFaceEmbedder embA;
    embA.queue.append(FakeFaceEmbedder::unit(2));
    FaceIndex a(tmp.path(), QStringLiteral("scope-a"), &detA, &embA);
    a.notifyPending(QStringLiteral("ma"), writePng(tmp.path(), QStringLiteral("a.png")));
    a.indexAtIdle();
    QVERIFY(a.confirmMatch(a.faces().at(0).id, QStringLiteral("user-jill")));

    FakeFaceDetector detB;
    FakeFaceEmbedder embB;
    FaceIndex b(tmp.path(), QStringLiteral("scope-b"), &detB, &embB);
    QVERIFY(b.save());

    QVERIFY(a.filePath() != b.filePath());
    QVERIFY(QFileInfo::exists(a.filePath()));
    QVERIFY(QFileInfo::exists(b.filePath()));

    const auto hitsA = a.score(FakeFaceEmbedder::unit(2), QStringLiteral("sface"),
                               {{QStringLiteral("user-jill"), jillSig()}});
    const auto hitsB = b.score(FakeFaceEmbedder::unit(2), QStringLiteral("sface"),
                               {{QStringLiteral("user-jill"), jillSig()}});
    QVERIFY(!hitsA.isEmpty());
    QCOMPARE(hitsA.at(0).cosine, 1.f);
    // B has no gallery; global jill is axis 0, probe is axis 2.
    QVERIFY(hitsB.isEmpty() || hitsB.at(0).cosine < 0.5f);
}

void TstFaceIndex::noSyncExportBackupMergeApi()
{
    const QString root = QStringLiteral(TP_CLIENT_ROOT);
    QFile h(QDir(root).filePath(QStringLiteral("src/faces/FaceIndex.h")));
    QVERIFY(h.open(QIODevice::ReadOnly));
    const QByteArray text = h.readAll().toLower();
    QVERIFY(!text.contains("sync"));
    QVERIFY(!text.contains("export"));
    QVERIFY(!text.contains("backup"));
    QVERIFY(!text.contains("merge"));
}

void TstFaceIndex::confirmMatchDoesNotMutateSignature()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    idx.notifyPending(QStringLiteral("m"), writePng(tmp.path(), QStringLiteral("a.png")));
    idx.indexAtIdle();
    FaceSignature sig = jillSig();
    const QByteArray before = sig.serialize();
    QVERIFY(idx.confirmMatch(idx.faces().at(0).id, QStringLiteral("user-jill")));
    QCOMPARE(sig.serialize(), before);
    QCOMPARE(sig.vectors().size(), 1);
}

void TstFaceIndex::galleryParticipatesInScoringInsideScopeOnly()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    emb.queue.append(FakeFaceEmbedder::unit(4));
    FaceIndex a(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    a.notifyPending(QStringLiteral("m"), writePng(tmp.path(), QStringLiteral("a.png")));
    a.indexAtIdle();
    QVERIFY(a.confirmMatch(a.faces().at(0).id, QStringLiteral("user-jill")));

    const FaceSignature global = jillSig();
    const auto inA = a.score(FakeFaceEmbedder::unit(4), QStringLiteral("sface"),
                             {{QStringLiteral("user-jill"), global}});
    QVERIFY(!inA.isEmpty());
    QCOMPARE(inA.at(0).cosine, 1.f);

    FaceIndex b(tmp.path(), QStringLiteral("scope-b"));
    const auto inB = b.score(FakeFaceEmbedder::unit(4), QStringLiteral("sface"),
                             {{QStringLiteral("user-jill"), global}});
    QVERIFY(inB.isEmpty() || inB.at(0).cosine < 0.5f);
}

void TstFaceIndex::idleRuleDetectorStaysZeroOnWritePath()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    idx.notifyPending(QStringLiteral("m1"), writePng(tmp.path(), QStringLiteral("a.png")));
    QCOMPARE(det.calls, 0);
    QVERIFY(idx.save());
    QCOMPARE(det.calls, 0);
}

void TstFaceIndex::indexAtIdleIsTheOnlyDetectorIncrement()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    const QString png = writePng(tmp.path(), QStringLiteral("a.png"));
    idx.notifyPending(QStringLiteral("m1"), png);
    QCOMPARE(det.calls, 0);
    idx.indexAtIdle();
    QCOMPARE(det.calls, 1);
    idx.indexAtIdle();
    QCOMPARE(det.calls, 1);
}

void TstFaceIndex::atomicWriteLeavesNoTmp()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    QVERIFY(idx.save());
    QVERIFY(QFileInfo::exists(idx.filePath()));
    QVERIFY(!QFileInfo::exists(idx.filePath() + QStringLiteral(".tmp")));
}

void TstFaceIndex::missingFileLoadsEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("missing-scope"));
    QVERIFY(idx.load());
    QCOMPARE(idx.faces().size(), 0);
    QCOMPARE(idx.matches().size(), 0);
    QCOMPARE(idx.gallery().size(), 0);
    QVERIFY(idx.loadError().isEmpty());
}

void TstFaceIndex::corruptFileRefusesAndKeepsLastGood()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    idx.notifyPending(QStringLiteral("m"), writePng(tmp.path(), QStringLiteral("a.png")));
    idx.indexAtIdle();
    QCOMPARE(idx.faces().size(), 1);
    {
        QFile f(idx.filePath());
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write("not-json");
    }
    QVERIFY(!idx.load());
    QVERIFY(idx.loadError().contains(QStringLiteral("corrupt")));
    QCOMPARE(idx.faces().size(), 1);
}

void TstFaceIndex::missingPendingFileIsKept()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    idx.notifyPending(QStringLiteral("gone"),
                      QDir(tmp.path()).filePath(QStringLiteral("no-such.png")));
    idx.indexAtIdle();
    QCOMPARE(det.calls, 0);
    QCOMPARE(idx.faces().size(), 0);
    QCOMPARE(idx.pending().size(), 1);
}

void TstFaceIndex::pendingSurvivesSaveLoad()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString png = writePng(tmp.path(), QStringLiteral("a.png"));
    {
        FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
        idx.notifyPending(QStringLiteral("media-1"), png);
        QCOMPARE(idx.pending().size(), 1);
    }
    FaceIndex again(tmp.path(), QStringLiteral("scope-a"));
    QVERIFY(again.load());
    QCOMPARE(again.pending().size(), 1);
    QCOMPARE(again.pending().at(0).mediaId, QStringLiteral("media-1"));
    QCOMPARE(again.pending().at(0).path, png);
}

void TstFaceIndex::leftoverKeysSurviveSaveLoad()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    QJsonObject face;
    face.insert(QStringLiteral("id"), QStringLiteral("face-keep"));
    face.insert(QStringLiteral("media_id"), QStringLiteral("m"));
    face.insert(QStringLiteral("x"), 0);
    face.insert(QStringLiteral("y"), 0);
    face.insert(QStringLiteral("w"), 1);
    face.insert(QStringLiteral("h"), 1);
    face.insert(QStringLiteral("score"), 1);
    face.insert(QStringLiteral("embedding"),
                FaceSignature::encodeVector(FakeFaceEmbedder::unit(0)));
    face.insert(QStringLiteral("note"), QStringLiteral("keep"));
    QJsonObject obj;
    obj.insert(QStringLiteral("version"), 1);
    obj.insert(QStringLiteral("faces"), QJsonArray{face});
    obj.insert(QStringLiteral("matches"), QJsonArray{});
    obj.insert(QStringLiteral("gallery"), QJsonArray{});
    obj.insert(QStringLiteral("extra_top"), QStringLiteral("keep-top"));
    writeJson(idx.filePath(), obj);
    QVERIFY(idx.load());
    QVERIFY(idx.save());
    const QJsonObject back = readJson(idx.filePath());
    QCOMPARE(back.value(QStringLiteral("extra_top")).toString(), QStringLiteral("keep-top"));
    QCOMPARE(back.value(QStringLiteral("faces")).toArray().at(0).toObject()
                 .value(QStringLiteral("note")).toString(),
             QStringLiteral("keep"));
}

void TstFaceIndex::defaultRootIsAppDataFaces()
{
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlanner"));
    QCoreApplication::setApplicationName(QStringLiteral("TripPlanner"));
    const QString root = FaceIndex::defaultRoot();
    const QString norm = QDir::fromNativeSeparators(root);
    QVERIFY(norm.contains(QStringLiteral("AppData/Roaming/TripPlanner/TripPlanner")));
}

void TstFaceIndex::notifyPendingIgnoresEmpty()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    idx.notifyPending(QString(), QStringLiteral("x.png"));
    idx.notifyPending(QStringLiteral("m"), QString());
    QCOMPARE(idx.pending().size(), 0);
}

void TstFaceIndex::confirmMatchRefusesUnknownFace()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    QVERIFY(!idx.confirmMatch(QStringLiteral("missing"), QStringLiteral("user-jill")));
    QVERIFY(!idx.confirmMatch(QString(), QStringLiteral("user-jill")));
}

void TstFaceIndex::confirmMatchIsIdempotent()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    idx.notifyPending(QStringLiteral("m"), writePng(tmp.path(), QStringLiteral("a.png")));
    idx.indexAtIdle();
    const QString faceId = idx.faces().at(0).id;
    QVERIFY(idx.confirmMatch(faceId, QStringLiteral("user-jill")));
    QVERIFY(idx.confirmMatch(faceId, QStringLiteral("user-jill")));
    QCOMPARE(idx.matches().size(), 1);
    QVERIFY(!idx.confirmMatch(faceId, QStringLiteral("user-other")));
}

void TstFaceIndex::scoreRefusesWrongDim()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    const auto hits = idx.score(QVector<float>(4, 1.f), QStringLiteral("sface"),
                                {{QStringLiteral("user-jill"), jillSig()}});
    QCOMPARE(hits.size(), 0);
}

void TstFaceIndex::modelMismatchSkipsGlobalAndGallery()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    emb.queue.append(FakeFaceEmbedder::unit(6));
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    idx.notifyPending(QStringLiteral("m"), writePng(tmp.path(), QStringLiteral("a.png")));
    idx.indexAtIdle();
    QVERIFY(idx.confirmMatch(idx.faces().at(0).id, QStringLiteral("user-jill")));
    const auto hits = idx.score(FakeFaceEmbedder::unit(6), QStringLiteral("other"),
                                {{QStringLiteral("user-jill"), jillSig()}});
    QVERIFY(hits.isEmpty());
}

void TstFaceIndex::gallerySkippedWhenRowModelDiffers()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    QJsonObject gal;
    gal.insert(QStringLiteral("id"), QStringLiteral("g1"));
    gal.insert(QStringLiteral("user_id"), QStringLiteral("user-jill"));
    gal.insert(QStringLiteral("embedding"),
               FaceSignature::encodeVector(FakeFaceEmbedder::unit(4)));
    gal.insert(QStringLiteral("model"), QStringLiteral("old-sface"));
    QJsonObject obj;
    obj.insert(QStringLiteral("version"), 1);
    obj.insert(QStringLiteral("faces"), QJsonArray{});
    obj.insert(QStringLiteral("matches"), QJsonArray{});
    obj.insert(QStringLiteral("gallery"), QJsonArray{gal});
    writeJson(idx.filePath(), obj);
    QVERIFY(idx.load());
    const auto hits = idx.score(FakeFaceEmbedder::unit(4), QStringLiteral("sface"),
                                {{QStringLiteral("user-jill"), jillSig()}});
    QVERIFY(hits.isEmpty() || hits.at(0).cosine < 0.5f);
}

void TstFaceIndex::indexAtIdleWithoutBackendIsNoop()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    idx.notifyPending(QStringLiteral("m"), writePng(tmp.path(), QStringLiteral("a.png")));
    idx.indexAtIdle();
    QCOMPARE(idx.faces().size(), 0);
    QCOMPARE(idx.pending().size(), 1);
}

void TstFaceIndex::alreadyIndexedMediaIsNotDetectedAgain()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    const QString png = writePng(tmp.path(), QStringLiteral("a.png"));
    idx.notifyPending(QStringLiteral("m1"), png);
    idx.indexAtIdle();
    QCOMPARE(det.calls, 1);
    idx.notifyPending(QStringLiteral("m1"), png);
    idx.indexAtIdle();
    QCOMPARE(det.calls, 1);
    QCOMPARE(idx.faces().size(), 1);
}

void TstFaceIndex::refusesVersionZero()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    writeJson(idx.filePath(), QJsonObject{{QStringLiteral("version"), 0}});
    QVERIFY(!idx.load());
    QVERIFY(idx.loadError().contains(QStringLiteral("corrupt")));
}

void TstFaceIndex::unreadableIndexFails()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    QVERIFY(QDir().mkpath(idx.filePath()));
    QVERIFY(!idx.load());
    QVERIFY(!idx.loadError().isEmpty());
}

void TstFaceIndex::saveFailsWhenParentIsAFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    QFile blocker(QDir(tmp.path()).filePath(QStringLiteral("faces")));
    QVERIFY(blocker.open(QIODevice::WriteOnly));
    QVERIFY(blocker.write(QByteArrayLiteral("x")) == 1);
    blocker.close();
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    QVERIFY(!idx.save());
}

void TstFaceIndex::nullImagePendingDoesNotDetect()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("bad.bin"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QVERIFY(f.write(QByteArrayLiteral("not-an-image")) > 0);
    f.close();
    idx.notifyPending(QStringLiteral("m"), path);
    idx.indexAtIdle();
    QCOMPARE(det.calls, 0);
    QCOMPARE(idx.faces().size(), 0);
    QCOMPARE(idx.pending().size(), 1);
}

void TstFaceIndex::emptyEmbedDropsFace()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    det.next.append(fullBox());
    FakeFaceEmbedder emb;
    emb.queue.append(QVector<float>());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    idx.notifyPending(QStringLiteral("m"), writePng(tmp.path(), QStringLiteral("a.png")));
    idx.indexAtIdle();
    QCOMPARE(det.calls, 1);
    QCOMPARE(idx.faces().size(), 0);
}

void TstFaceIndex::assignsIdWhenRowOmitsIt()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    QJsonObject face;
    face.insert(QStringLiteral("media_id"), QStringLiteral("m"));
    face.insert(QStringLiteral("embedding"),
                FaceSignature::encodeVector(FakeFaceEmbedder::unit(0)));
    QJsonObject match;
    match.insert(QStringLiteral("face_id"), QStringLiteral("f"));
    match.insert(QStringLiteral("user_id"), QStringLiteral("u"));
    QJsonObject gal;
    gal.insert(QStringLiteral("user_id"), QStringLiteral("u"));
    gal.insert(QStringLiteral("embedding"),
               FaceSignature::encodeVector(FakeFaceEmbedder::unit(0)));
    QJsonObject pend;
    pend.insert(QStringLiteral("media_id"), QStringLiteral("m"));
    pend.insert(QStringLiteral("path"), QStringLiteral("x.png"));
    QJsonObject obj;
    obj.insert(QStringLiteral("version"), 1);
    obj.insert(QStringLiteral("faces"), QJsonArray{face});
    obj.insert(QStringLiteral("matches"), QJsonArray{match});
    obj.insert(QStringLiteral("gallery"), QJsonArray{gal});
    obj.insert(QStringLiteral("pending"), QJsonArray{pend});
    writeJson(idx.filePath(), obj);
    QVERIFY(idx.load());
    QVERIFY(!idx.faces().at(0).id.isEmpty());
    QVERIFY(!idx.matches().at(0).id.isEmpty());
    QVERIFY(!idx.gallery().at(0).id.isEmpty());
    QVERIFY(!idx.pending().at(0).id.isEmpty());
}

void TstFaceIndex::notifyPendingDedupesMediaId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    const QString png = writePng(tmp.path(), QStringLiteral("a.png"));
    idx.notifyPending(QStringLiteral("m1"), png);
    idx.notifyPending(QStringLiteral("m1"), png);
    QCOMPARE(idx.pending().size(), 1);
}

void TstFaceIndex::outOfBoundsBoxStillEmbeds()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeFaceDetector det;
    DetectedFace box;
    box.x = 100;
    box.y = 100;
    box.w = 1;
    box.h = 1;
    box.score = 0.5f;
    det.next.append(box);
    FakeFaceEmbedder emb;
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"), &det, &emb);
    idx.notifyPending(QStringLiteral("m"), writePng(tmp.path(), QStringLiteral("a.png")));
    idx.indexAtIdle();
    QCOMPARE(det.calls, 1);
    QCOMPARE(idx.faces().size(), 1);
}

void TstFaceIndex::saveFailsWhenTmpIsADirectory()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    QVERIFY(QDir().mkpath(QFileInfo(idx.filePath()).absolutePath()));
    QVERIFY(QDir().mkpath(idx.filePath() + QStringLiteral(".tmp")));
    QVERIFY(!idx.save());
}

void TstFaceIndex::scoreOrdersTwoPeople()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FaceIndex idx(tmp.path(), QStringLiteral("scope-a"));
    FakeFaceEmbedder emb;
    emb.queue.append(FakeFaceEmbedder::unit(0));
    EnrollmentPhoto photo;
    photo.image = QImage(8, 8, QImage::Format_RGB888);
    photo.image.fill(Qt::white);
    const FaceSignature jill = FaceSignature::compute({photo}, emb);
    emb.queue.append(FakeFaceEmbedder::unit(1));
    const FaceSignature kelby = FaceSignature::compute({photo}, emb);
    const auto hits = idx.score(FakeFaceEmbedder::unit(0), QStringLiteral("sface"),
                                {{QStringLiteral("user-jill"), jill},
                                 {QStringLiteral("user-kelby"), kelby}});
    QCOMPARE(hits.size(), 2);
    QCOMPARE(hits.at(0).userId, QStringLiteral("user-jill"));
    QCOMPARE(hits.at(0).cosine, 1.f);
    QCOMPARE(hits.at(1).userId, QStringLiteral("user-kelby"));
}

QTEST_MAIN(TstFaceIndex)
#include "tst_face_index.moc"
