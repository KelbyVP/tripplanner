// FaceSignature: five vectors, best cosine, 4 KB ceiling. No ONNX.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include <type_traits>

#include "EnrollmentPhoto.h"
#include "FaceSignature.h"
#include "FakeFaceBackend.h"

class TstFaceSignature : public QObject
{
    Q_OBJECT

private slots:
    void computeKeepsOneVector();
    void computeKeepsFiveVectorsNeverAverages();
    void computeRefusesSixPhotos();
    void computeRefusesEmptyList();
    void computeSkipsNullPhoto();
    void matchUsesBestCosineAcrossFive();
    void vectorsAreL2Normalized128();
    void l2NormalizeZeroIsEmpty();
    void modelMismatchInvalidates();
    void emptyModelNeverMatches();
    void serializeParseRoundTripUnder4096();
    void fiveVectorSerializeStaysUnder4096();
    void oversizePayloadRefused();
    void parseRefusesWrongDimension();
    void parseRefusesBadJson();
    void parseRefusesEmpty();
    void onlyEnrollmentPhotoCompilesOnCompute();
    void cosineOfOrthogonalIsZero();
    void encodeRefusesWrongLength();
};

namespace {

EnrollmentPhoto still()
{
    EnrollmentPhoto photo;
    photo.image = QImage(8, 8, QImage::Format_RGB888);
    photo.image.fill(Qt::white);
    return photo;
}

QVector<EnrollmentPhoto> stills(int n)
{
    QVector<EnrollmentPhoto> out;
    out.reserve(n);
    for (int i = 0; i < n; ++i)
        out.append(still());
    return out;
}

} // namespace

void TstFaceSignature::computeKeepsOneVector()
{
    FakeFaceEmbedder emb;
    emb.queue.append(FakeFaceEmbedder::unit(3));
    const FaceSignature sig = FaceSignature::compute(stills(1), emb);
    QVERIFY(sig.isValid());
    QCOMPARE(sig.vectors().size(), 1);
    QCOMPARE(sig.modelId(), QStringLiteral("sface"));
    QCOMPARE(emb.calls, 1);
}

void TstFaceSignature::computeKeepsFiveVectorsNeverAverages()
{
    FakeFaceEmbedder emb;
    for (int i = 0; i < 5; ++i)
        emb.queue.append(FakeFaceEmbedder::unit(i));
    const FaceSignature sig = FaceSignature::compute(stills(5), emb);
    QVERIFY(sig.isValid());
    QCOMPARE(sig.vectors().size(), 5);
    for (int i = 0; i < 5; ++i) {
        QCOMPARE(sig.vectors().at(i).size(), 128);
        QCOMPARE(sig.vectors().at(i).at(i), 1.f);
    }
    // An average of the five units would be 0.2 on each of the first five axes.
    QVERIFY(sig.vectors().at(0).at(0) > 0.9f);
    QVERIFY(sig.vectors().at(1).at(1) > 0.9f);
}

void TstFaceSignature::computeRefusesSixPhotos()
{
    FakeFaceEmbedder emb;
    const FaceSignature sig = FaceSignature::compute(stills(6), emb);
    QVERIFY(!sig.isValid());
    QCOMPARE(sig.vectors().size(), 0);
    QCOMPARE(emb.calls, 0);
}

void TstFaceSignature::computeRefusesEmptyList()
{
    FakeFaceEmbedder emb;
    const FaceSignature sig = FaceSignature::compute({}, emb);
    QVERIFY(!sig.isValid());
    QCOMPARE(emb.calls, 0);
}

void TstFaceSignature::computeSkipsNullPhoto()
{
    FakeFaceEmbedder emb;
    QVector<EnrollmentPhoto> photos;
    photos.append(EnrollmentPhoto{});
    photos.append(still());
    const FaceSignature sig = FaceSignature::compute(photos, emb);
    QVERIFY(sig.isValid());
    QCOMPARE(sig.vectors().size(), 1);
}

void TstFaceSignature::matchUsesBestCosineAcrossFive()
{
    FakeFaceEmbedder emb;
    for (int i = 0; i < 5; ++i)
        emb.queue.append(FakeFaceEmbedder::unit(i));
    const FaceSignature sig = FaceSignature::compute(stills(5), emb);
    float best = -99.f;
    QVERIFY(sig.match(FakeFaceEmbedder::unit(3), QStringLiteral("sface"), &best));
    QCOMPARE(best, 1.f);
    QVERIFY(sig.match(FakeFaceEmbedder::unit(7), QStringLiteral("sface"), &best));
    QCOMPARE(best, 0.f);
}

void TstFaceSignature::vectorsAreL2Normalized128()
{
    FakeFaceEmbedder emb;
    emb.queue.append(FakeFaceEmbedder::unnormalized());
    const FaceSignature sig = FaceSignature::compute(stills(1), emb);
    QVERIFY(sig.isValid());
    QCOMPARE(sig.vectors().at(0).size(), 128);
    QCOMPARE(sig.vectors().at(0).at(0), 0.6f);
    QCOMPARE(sig.vectors().at(0).at(1), 0.8f);
    float norm = 0.f;
    for (float x : sig.vectors().at(0))
        norm += x * x;
    QVERIFY(qAbs(norm - 1.f) < 1e-5f);
}

void TstFaceSignature::l2NormalizeZeroIsEmpty()
{
    QCOMPARE(FaceSignature::l2Normalize(QVector<float>(128, 0.f)).size(), 0);
    QCOMPARE(FaceSignature::l2Normalize(QVector<float>(4, 1.f)).size(), 0);
}

void TstFaceSignature::modelMismatchInvalidates()
{
    FakeFaceEmbedder emb;
    const FaceSignature sig = FaceSignature::compute(stills(1), emb);
    QVERIFY(sig.isValid());
    QVERIFY(!sig.modelMatches(QStringLiteral("other")));
    float best = 0.f;
    QVERIFY(!sig.match(FakeFaceEmbedder::unit(0), QStringLiteral("other"), &best));
}

void TstFaceSignature::emptyModelNeverMatches()
{
    FaceSignature empty;
    QVERIFY(!empty.modelMatches(QStringLiteral("sface")));
    QVERIFY(!empty.isValid());
}

void TstFaceSignature::serializeParseRoundTripUnder4096()
{
    FakeFaceEmbedder emb;
    for (int i = 0; i < 5; ++i)
        emb.queue.append(FakeFaceEmbedder::unit(i));
    const FaceSignature sig = FaceSignature::compute(stills(5), emb);
    const QByteArray json = sig.serialize();
    QVERIFY(json.size() < FaceSignature::kMaxBytes);
    const FaceSignature back = FaceSignature::parse(json);
    QVERIFY(back.isValid());
    QCOMPARE(back.modelId(), sig.modelId());
    QCOMPARE(back.vectors().size(), 5);
    for (int i = 0; i < 5; ++i)
        QCOMPARE(back.vectors().at(i).at(i), 1.f);
}

void TstFaceSignature::fiveVectorSerializeStaysUnder4096()
{
    FakeFaceEmbedder emb;
    for (int i = 0; i < 5; ++i)
        emb.queue.append(FakeFaceEmbedder::unit(i + 10));
    const QByteArray json = FaceSignature::compute(stills(5), emb).serialize();
    QVERIFY(json.size() > 0);
    QVERIFY(json.size() <= 4096);
}

void TstFaceSignature::oversizePayloadRefused()
{
    const QByteArray tooBig(4097, 'x');
    const FaceSignature sig = FaceSignature::parse(tooBig);
    QVERIFY(!sig.isValid());
    QVERIFY(sig.error().contains(QStringLiteral("4096")));
}

void TstFaceSignature::parseRefusesWrongDimension()
{
    const QString shortVec = FaceSignature::encodeVector(QVector<float>(8, 1.f));
    QVERIFY(shortVec.isEmpty());
    const FaceSignature sig = FaceSignature::parse(
        QByteArrayLiteral("{\"model\":\"sface\",\"vectors\":[\"YQ==\"]}"));
    QVERIFY(!sig.isValid());
}

void TstFaceSignature::parseRefusesBadJson()
{
    QVERIFY(!FaceSignature::parse(QByteArrayLiteral("not-json")).isValid());
    QVERIFY(!FaceSignature::parse(QByteArrayLiteral("[]")).isValid());
}

void TstFaceSignature::parseRefusesEmpty()
{
    QVERIFY(!FaceSignature::parse(QByteArray()).isValid());
    QVERIFY(!FaceSignature::parse(QByteArrayLiteral("{\"model\":\"sface\",\"vectors\":[]}")).isValid());
    QVERIFY(!FaceSignature::parse(
                QByteArrayLiteral("{\"model\":\"sface\",\"vectors\":[\"a\",\"b\",\"c\",\"d\",\"e\",\"f\"]}")).isValid());
    float best = 0.f;
    QVERIFY(!FaceSignature().match(FakeFaceEmbedder::unit(0), QStringLiteral("sface"), &best));
    FakeFaceEmbedder emb;
    const FaceSignature sig = FaceSignature::compute(stills(1), emb);
    QVERIFY(!sig.match(FakeFaceEmbedder::unit(0), QStringLiteral("sface"), nullptr));
    QCOMPARE(FaceSignature().bestCosine(FakeFaceEmbedder::unit(0)), -1.f);
}

void TstFaceSignature::onlyEnrollmentPhotoCompilesOnCompute()
{
    constexpr bool imageOk =
        std::is_invocable_v<decltype(FaceSignature::compute<QImage>), const QImage &>;
    constexpr bool bytesOk =
        std::is_invocable_v<decltype(FaceSignature::compute<QByteArray>), const QByteArray &>;
    QVERIFY(!imageOk);
    QVERIFY(!bytesOk);
}

void TstFaceSignature::cosineOfOrthogonalIsZero()
{
    QCOMPARE(FaceSignature::cosine(FakeFaceEmbedder::unit(0), FakeFaceEmbedder::unit(1)), 0.f);
    QCOMPARE(FaceSignature::cosine(FakeFaceEmbedder::unit(0), FakeFaceEmbedder::unit(0)), 1.f);
    QCOMPARE(FaceSignature::cosine(QVector<float>(4, 1.f), FakeFaceEmbedder::unit(0)), 0.f);
}

void TstFaceSignature::encodeRefusesWrongLength()
{
    QVERIFY(FaceSignature::encodeVector(QVector<float>(127, 1.f)).isEmpty());
    QVERIFY(FaceSignature::decodeVector(QStringLiteral("????")).isEmpty());
}

QTEST_MAIN(TstFaceSignature)
#include "tst_face_signature.moc"
