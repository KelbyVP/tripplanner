// Brief 15 PR 6. OnnxFaceBackend is structural: no model load in ctest.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include "support/RepoBytes.h"

namespace {

using tptest::readRepo;

QString backendPath()
{
    return QDir(QStringLiteral(TP_REPO_ROOT))
        .filePath(QStringLiteral("client/vision-onnx/OnnxFaceBackend.cpp"));
}

} // namespace

class TstFaceBackend : public QObject
{
    Q_OBJECT

private slots:
    void notOnTripPlannerClient();
    void verifyUiExemptsExactBackendFile();
    void sourceLivesUnderClientFacesWithoutNetwork();
    void consumesYunetAndSfaceNotOcec();
    void compilesRealYunetSfaceLoadPath();
};

void TstFaceBackend::notOnTripPlannerClient()
{
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!client.isEmpty(), "client/CMakeLists.txt is missing");
    QVERIFY2(!client.contains("OnnxFaceBackend.cpp"),
             "TripPlannerClient must not compile OnnxFaceBackend.cpp");
    const QByteArray onnx = readRepo(QStringLiteral("client/vision-onnx/CMakeLists.txt"));
    QVERIFY2(onnx.contains("OnnxFaceBackend.cpp"),
             "OnnxFaceBackend.cpp compiles into TripPlannerOnnx");
    const QByteArray app = readRepo(QStringLiteral("app/CMakeLists.txt"));
    QVERIFY2(app.contains("TripPlannerOnnx"),
             "TripPlannerApp links TripPlannerOnnx");
}

void TstFaceBackend::verifyUiExemptsExactBackendFile()
{
    QVERIFY2(QFileInfo(backendPath()).isFile(),
             "OnnxFaceBackend.cpp is missing; exemption is untestable");
    const QByteArray text = readRepo(QStringLiteral("tools/coverage.ps1"));
    QVERIFY2(!text.isEmpty(), "verify-ui.ps1 is missing");
    QVERIFY2(text.contains("OnnxFaceBackend.cpp"),
             "verify-ui.ps1 does not name OnnxFaceBackend.cpp");
    QVERIFY2(text.contains("-ieq \"OnnxFaceBackend.cpp\"")
                 || text.contains("-eq \"OnnxFaceBackend.cpp\""),
             "exemption is not an exact file name compare");
    QVERIFY2(text.contains("-ieq \"OrtSession.cpp\"")
                 || text.contains("-eq \"OrtSession.cpp\""),
             "OrtSession.cpp exemption is not an exact file name compare");
    QVERIFY2(!text.contains("OnnxFace*.cpp"), "exemption uses a wildcard");
    QVERIFY2(!text.contains("*FaceBackend*"), "exemption uses a wildcard");
}

void TstFaceBackend::sourceLivesUnderClientFacesWithoutNetwork()
{
    const QFileInfo info(backendPath());
    QVERIFY(info.isFile());
    QCOMPARE(info.fileName(), QStringLiteral("OnnxFaceBackend.cpp"));
    const QString abs = QDir::fromNativeSeparators(info.absoluteFilePath());
    QVERIFY2(abs.contains(QStringLiteral("/client/vision-onnx/")),
             "OnnxFaceBackend.cpp must live under client/vision-onnx/");

    const QByteArray cpp = readRepo(QStringLiteral("client/vision-onnx/OnnxFaceBackend.cpp"));
    const QByteArray hdr = readRepo(QStringLiteral("client/vision-onnx/OnnxFaceBackend.h"));
    QVERIFY(!cpp.contains("QNetwork"));
    QVERIFY(!cpp.contains("http://"));
    QVERIFY(!cpp.contains("https://"));
    QVERIFY(!cpp.contains("PocketBase"));
    QVERIFY(!cpp.contains(":8091"));
    QVERIFY(!hdr.contains("QNetwork"));
    QVERIFY(!hdr.contains("http://"));
    QVERIFY(!hdr.contains("https://"));
    QVERIFY(!hdr.contains("PocketBase"));
    QVERIFY(!hdr.contains(":8091"));
}

void TstFaceBackend::consumesYunetAndSfaceNotOcec()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/vision-onnx/OnnxFaceBackend.cpp"));
    QVERIFY2(!cpp.isEmpty(), "OnnxFaceBackend.cpp is missing");
    QVERIFY2(cpp.contains("yunet.onnx"), "must consume yunet.onnx");
    QVERIFY2(cpp.contains("sface.onnx"), "must consume sface.onnx");
    QVERIFY2(!cpp.contains("ocec.onnx"), "PR 9 owns ocec.onnx");
    QVERIFY2(!cpp.contains("download"), "must not download models");
}

void TstFaceBackend::compilesRealYunetSfaceLoadPath()
{
    const QByteArray cpp = readRepo(QStringLiteral("client/vision-onnx/OnnxFaceBackend.cpp"));
    QVERIFY2(!cpp.isEmpty(), "OnnxFaceBackend.cpp is missing");
    QVERIFY2(cpp.contains("Ort::Session"), "must construct Ort::Session for YuNet/SFace");
    QVERIFY2(cpp.contains(".Run("), "must run the sessions");
    QVERIFY2(cpp.contains("yunet.onnx"), "must consume yunet.onnx");
    QVERIFY2(cpp.contains("sface.onnx"), "must consume sface.onnx");
    const QByteArray spec = readRepo(QStringLiteral("client/faces/FaceModelSpec.h"));
    QVERIFY2(spec.contains("constexpr int kSfaceDim = 128;"), "SFace embedding is 128-d");
    QVERIFY2(spec.contains("constexpr int kSfaceEdge = 112;"), "SFace crop is 112");
    QVERIFY2(cpp.contains("kSfaceDim"), "the embedding length is the shared constant");
    QVERIFY2(cpp.contains("kSfaceEdge"), "the crop edge is the shared constant");
    QVERIFY2(!cpp.contains("ocec.onnx"), "PR 9 owns ocec.onnx");
    QVERIFY2(cpp.contains("TP_HAS_ORT"),
             "real load path compiles where ORT is linked");
    const QByteArray appCmake = readRepo(QStringLiteral("app/CMakeLists.txt"));
    QVERIFY2(appCmake.contains("TripPlannerOnnx"),
             "TripPlannerApp must link the ORT load path");
    const QByteArray cmake = readRepo(QStringLiteral("client/vision-onnx/CMakeLists.txt"));
    QVERIFY2(cmake.contains("TP_HAS_ORT"),
             "TripPlannerOnnx must compile the ORT load path");
    QVERIFY2(cmake.contains("OnnxFaceBackend.cpp"),
             "OnnxFaceBackend.cpp compiles into TripPlannerOnnx");
    QVERIFY2(cmake.contains("OrtSession.cpp"),
             "OrtSession.cpp compiles into TripPlannerOnnx");
    QVERIFY2(!cpp.contains("dlopen(\"libonnxruntime.so\""),
             "OnnxFaceBackend must not dlopen ORT");
    const QByteArray client = readRepo(QStringLiteral("client/CMakeLists.txt"));
    QVERIFY2(!client.contains("OrtSession.cpp"),
             "TripPlannerClient must not compile OrtSession.cpp");
}

QTEST_MAIN(TstFaceBackend)
#include "tst_face_backend.moc"
