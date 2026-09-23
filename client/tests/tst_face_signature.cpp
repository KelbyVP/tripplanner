// Brief 15 PR 6. FaceSignature: EnrollmentPhoto only, five vectors, best cosine.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QVector>

#include "faces/EnrollmentPhoto.h"
#include "faces/FaceSignature.h"

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

QVector<float> axis(int i)
{
    QVector<float> v(128, 0.f);
    v[i] = 1.f;
    return v;
}

EnrollmentPhoto photoOn(int i)
{
    EnrollmentPhoto p;
    p.embedding = axis(i);
    p.model = QStringLiteral("sface");
    return p;
}

} // namespace

class TstFaceSignature : public QObject
{
    Q_OBJECT

private slots:
    void computeAcceptsEnrollmentPhotoOnly();
    void fiveVectorsStoredNotAveraged();
    void bestCosineWins();
    void modelMismatchIsNoMatch();
    void serializedJsonFitsFourKb();
};

void TstFaceSignature::computeAcceptsEnrollmentPhotoOnly()
{
    const QByteArray hdr = readRepo(QStringLiteral("client/faces/FaceSignature.h"));
    QVERIFY2(!hdr.isEmpty(), "FaceSignature.h is missing");
    const QString text = QString::fromUtf8(hdr);
    QVERIFY2(text.contains(QLatin1String("compute(const EnrollmentPhoto")),
             "compute takes EnrollmentPhoto");
    QRegularExpression deletedMedia(
        QStringLiteral("compute\\s*\\(\\s*const\\s+CaptureMedia\\s*&\\s*\\)\\s*=\\s*delete"));
    QVERIFY2(deletedMedia.match(text).hasMatch(),
             "CaptureMedia overload must be deleted");
    QRegularExpression deletedRecord(
        QStringLiteral("compute\\s*\\(\\s*const\\s+CaptureRecord\\s*&\\s*\\)\\s*=\\s*delete"));
    QVERIFY2(deletedRecord.match(text).hasMatch(),
             "CaptureRecord overload must be deleted");

    const QByteArray enroll = readRepo(QStringLiteral("client/faces/EnrollmentPhoto.h"));
    QVERIFY2(!enroll.isEmpty(), "EnrollmentPhoto.h is missing");
    QVERIFY2(enroll.contains("struct EnrollmentPhoto"), "EnrollmentPhoto is a distinct type");
    QVERIFY2(enroll.contains("struct CaptureMedia"), "CaptureMedia is a sibling type");
    QVERIFY2(!enroll.contains("operator EnrollmentPhoto"),
             "CaptureMedia must not convert to EnrollmentPhoto");

    const QByteArray faces = readRepo(QStringLiteral("client/faces/FaceSignature.h"))
        + readRepo(QStringLiteral("client/faces/FaceIndex.cpp"));
    QVERIFY2(!QRegularExpression(QStringLiteral("compute\\s*\\(\\s*[a-zA-Z_]*[Rr]ecord"))
                 .match(QString::fromUtf8(faces))
                 .hasMatch()
             || QString::fromUtf8(faces).contains(QLatin1String("= delete")),
             "no CaptureRecord may reach a live compute(");

    const EnrollmentPhoto one = photoOn(0);
    const FaceSignature sig = FaceSignature::compute(one);
    QCOMPARE(sig.vectorCount(), 1);
}

void TstFaceSignature::fiveVectorsStoredNotAveraged()
{
    QVector<EnrollmentPhoto> photos;
    for (int i = 0; i < 5; ++i)
        photos.append(photoOn(i));
    const FaceSignature sig = FaceSignature::compute(photos);
    QCOMPARE(sig.vectorCount(), 5);
    const QByteArray json = sig.toJson();
    QVERIFY(json.contains("\"vectors\""));
    QCOMPARE(FaceSignature::fromJson(json).vectorCount(), 5);

    const FaceMatchResult hit = sig.match(axis(0), QStringLiteral("sface"));
    QVERIFY(hit.ok);
    QVERIFY(hit.cosine > 0.99f);

    photos.append(photoOn(5));
    QCOMPARE(FaceSignature::compute(photos).vectorCount(), 5);
}

void TstFaceSignature::bestCosineWins()
{
    QVector<EnrollmentPhoto> photos;
    photos.append(photoOn(0));
    photos.append(photoOn(1));
    const FaceSignature sig = FaceSignature::compute(photos);
    QVector<float> probe(128, 0.f);
    probe[0] = 0.2f;
    probe[1] = 0.8f;
    const FaceMatchResult hit = sig.match(probe, QStringLiteral("sface"));
    QVERIFY(hit.ok);
    QVERIFY(hit.cosine > 0.9f);
    const float againstFirst = sig.match(axis(0), QStringLiteral("sface")).cosine;
    Q_UNUSED(againstFirst);
    const FaceSignature onlyFirst = FaceSignature::compute(photoOn(0));
    QVERIFY(hit.cosine > onlyFirst.match(probe, QStringLiteral("sface")).cosine);
}

void TstFaceSignature::modelMismatchIsNoMatch()
{
    const FaceSignature sig = FaceSignature::compute(photoOn(0));
    QVERIFY(!sig.match(axis(0), QStringLiteral("other")).ok);
    QVERIFY(sig.match(axis(0), QStringLiteral("sface")).ok);
}

void TstFaceSignature::serializedJsonFitsFourKb()
{
    QVector<EnrollmentPhoto> photos;
    for (int i = 0; i < 5; ++i) {
        EnrollmentPhoto p;
        p.model = QStringLiteral("sface");
        p.embedding.resize(128);
        for (int j = 0; j < 128; ++j)
            p.embedding[j] = float((i + 1) * (j + 3) % 19) / 18.f;
        photos.append(p);
    }
    const QByteArray json = FaceSignature::compute(photos).toJson();
    QVERIFY2(json.size() <= 4096,
             qPrintable(QStringLiteral("json size %1").arg(json.size())));
    QVERIFY(!json.isEmpty());

    QCOMPARE(FaceSignature::l2Normalize(QVector<float>(128, 0.f)).size(), 128);
    QCOMPARE(FaceSignature::cosine(QVector<float>(), QVector<float>()), -1.f);
    QCOMPARE(FaceSignature::fromJson(QByteArrayLiteral("{")).vectorCount(), 0);
    QCOMPARE(FaceSignature::fromJson(
                 QByteArrayLiteral("{\"model\":\"sface\",\"vectors\":[1]}")).vectorCount(),
             0);
    QCOMPARE(FaceSignature::fromJson(
                 QByteArrayLiteral("{\"model\":\"sface\",\"vectors\":[\"YQ==\"]}")).vectorCount(),
             0);
    FaceSignature empty;
    QCOMPARE(empty.bestCosine(QVector<float>(128, 1.f)), -1.f);
    QVERIFY(!empty.match(axis(0), QStringLiteral("sface")).ok);
    empty.setModel(QStringLiteral("sface"));
    QVERIFY(!empty.match(axis(0), QStringLiteral("sface")).ok);
    EnrollmentPhoto shortVec;
    shortVec.model = QStringLiteral("sface");
    shortVec.embedding = QVector<float>{1.f, 0.f};
    QCOMPARE(FaceSignature::compute(shortVec).vectorCount(), 0);
}

QTEST_MAIN(TstFaceSignature)
#include "tst_face_signature.moc"
