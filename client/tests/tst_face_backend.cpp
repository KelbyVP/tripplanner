// Fake FaceDetector / FaceEmbedder contract. ctest never loads a model.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QImage>

#include "FaceDetector.h"
#include "FaceEmbedder.h"
#include "FakeFaceBackend.h"

class TstFaceBackend : public QObject
{
    Q_OBJECT

private slots:
    void fakeDetectReturnsScriptedBoxes();
    void fakeDetectOnNullImageIsEmpty();
    void fakeEmbedReturnsQueuedVector();
    void fakeEmbedOnNullImageIsEmpty();
    void fakeEmbedFallsBackToUnit();
    void fakeModelIdIsSface();
    void unitVectorHasDim128();
    void ctestNeverLoadsAModel();
    void testBinaryDoesNotLinkOnnxBackend();
};

void TstFaceBackend::fakeDetectReturnsScriptedBoxes()
{
    FakeFaceDetector det;
    DetectedFace box;
    box.x = 1;
    box.y = 2;
    box.w = 3;
    box.h = 4;
    box.score = 0.9f;
    det.next.append(box);
    QImage img(8, 8, QImage::Format_RGB888);
    img.fill(Qt::black);
    const QVector<DetectedFace> out = det.detect(img);
    QCOMPARE(det.calls, 1);
    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).x, 1.f);
    QCOMPARE(out.at(0).score, 0.9f);
}

void TstFaceBackend::fakeDetectOnNullImageIsEmpty()
{
    FakeFaceDetector det;
    DetectedFace box;
    box.w = 4;
    box.h = 4;
    det.next.append(box);
    QCOMPARE(det.detect(QImage()).size(), 0);
    QCOMPARE(det.calls, 1);
}

void TstFaceBackend::fakeEmbedReturnsQueuedVector()
{
    FakeFaceEmbedder emb;
    emb.queue.append(FakeFaceEmbedder::unit(5));
    QImage img(8, 8, QImage::Format_RGB888);
    img.fill(Qt::white);
    const QVector<float> v = emb.embed(img);
    QCOMPARE(emb.calls, 1);
    QCOMPARE(v.size(), 128);
    QCOMPARE(v.at(5), 1.f);
}

void TstFaceBackend::fakeEmbedOnNullImageIsEmpty()
{
    FakeFaceEmbedder emb;
    QCOMPARE(emb.embed(QImage()).size(), 0);
    QCOMPARE(emb.calls, 1);
}

void TstFaceBackend::fakeEmbedFallsBackToUnit()
{
    FakeFaceEmbedder emb;
    QImage img(4, 4, QImage::Format_RGB888);
    img.fill(Qt::red);
    const QVector<float> v = emb.embed(img);
    QCOMPARE(v.at(0), 1.f);
}

void TstFaceBackend::fakeModelIdIsSface()
{
    FakeFaceEmbedder emb;
    QCOMPARE(emb.modelId(), QStringLiteral("sface"));
}

void TstFaceBackend::unitVectorHasDim128()
{
    QCOMPARE(FakeFaceEmbedder::unit(0).size(), 128);
    QCOMPARE(FakeFaceEmbedder::unnormalized().at(0), 3.f);
}

void TstFaceBackend::ctestNeverLoadsAModel()
{
    FakeFaceDetector det;
    FakeFaceEmbedder emb;
    QImage img(8, 8, QImage::Format_RGB888);
    img.fill(Qt::black);
    QCOMPARE(det.detect(img).size(), 0);
    QCOMPARE(emb.embed(img).size(), 128);
    QCOMPARE(emb.modelId(), QStringLiteral("sface"));
}

void TstFaceBackend::testBinaryDoesNotLinkOnnxBackend()
{
    const QString root = QStringLiteral(TP_CLIENT_ROOT);
    QFile cmake(QDir(root).filePath(QStringLiteral("tests/CMakeLists.txt")));
    QVERIFY(cmake.open(QIODevice::ReadOnly));
    const QByteArray text = cmake.readAll();
    QVERIFY(!text.contains(QByteArrayLiteral("Onnx") + QByteArrayLiteral("FaceBackend")));
    QFile backend(QDir(root).filePath(QStringLiteral("src/faces/")
                                      + QStringLiteral("Onnx") + QStringLiteral("FaceBackend.cpp")));
    QVERIFY2(backend.exists(), "app-only backend source is missing");
    QFile header(QDir(root).filePath(QStringLiteral("src/faces/")
                                     + QStringLiteral("Onnx") + QStringLiteral("FaceBackend.h")));
    QVERIFY2(header.exists(), "app-only backend header is missing");
}

QTEST_MAIN(TstFaceBackend)
#include "tst_face_backend.moc"
