#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QString>
#include <QTemporaryDir>

#include "vision-onnx/OrtSession.h"

class TstOrtSession : public QObject
{
    Q_OBJECT

private slots:
    void selectsExactOnnxModelAmongMultipleResources();
    void rejectsUnanchoredSuffixCollisions();
    void supportsQrcSchemeAndColonPrefixDirectly();
    void disambiguatesDuplicateBasenameByRelativeSubpath();
    void prefersExistingFilesystemPathOverQrc();
    void missingModelDoesNotCrossLoadSiblingWeights();
    void emptyPathRefusesBareExtensionAndAcceptsNamedSuffix();
    void promptsLookupMatchesExactJsonResource();
};

void TstOrtSession::selectsExactOnnxModelAmongMultipleResources()
{
    QCOMPARE(ortLoadModelBytes(QStringLiteral("./yunet.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_YUNET"));
    QCOMPARE(ortLoadModelBytes(QStringLiteral("./sface.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_SFACE"));
    QCOMPARE(ortLoadModelBytes(QStringLiteral("./ocec.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_OCEC"));
    QCOMPARE(ortLoadModelBytes(QStringLiteral("app/assets/models/clip_vision_int8.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_CLIP"));
}

void TstOrtSession::rejectsUnanchoredSuffixCollisions()
{
    QCOMPARE(ortLoadModelBytes(QStringLiteral("yunet.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_YUNET"));
    QCOMPARE(ortLoadModelBytes(QStringLiteral("my_yunet.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_DECOY_MY_YUNET"));
}

void TstOrtSession::supportsQrcSchemeAndColonPrefixDirectly()
{
    QCOMPARE(ortLoadModelBytes(QStringLiteral("qrc:/tp_ort_test/models/sface.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_SFACE"));
    QCOMPARE(ortLoadModelBytes(QStringLiteral(":/tp_ort_test/models/ocec.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_OCEC"));
}

void TstOrtSession::disambiguatesDuplicateBasenameByRelativeSubpath()
{
    QCOMPARE(ortLoadModelBytes(QStringLiteral("models/shared.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_MODELS_SHARED"));
    QCOMPARE(ortLoadModelBytes(QStringLiteral("alt/shared.onnx"), ".onnx"),
             QByteArrayLiteral("WEIGHTS_ALT_SHARED"));
}

void TstOrtSession::prefersExistingFilesystemPathOverQrc()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString diskPath = dir.filePath(QStringLiteral("yunet.onnx"));
    QFile f(diskPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("DISK_OVERRIDE_YUNET");
    f.close();
    QCOMPARE(ortLoadModelBytes(diskPath, ".onnx"),
             QByteArrayLiteral("DISK_OVERRIDE_YUNET"));
}

void TstOrtSession::missingModelDoesNotCrossLoadSiblingWeights()
{
    QVERIFY(ortLoadModelBytes(QStringLiteral("nonexistent_model.onnx"), ".onnx").isEmpty());
}

void TstOrtSession::emptyPathRefusesBareExtensionAndAcceptsNamedSuffix()
{
    QVERIFY(ortLoadModelBytes(QString(), ".onnx").isEmpty());
    QCOMPARE(ortLoadModelBytes(QString(), "screen_prompts.json"),
             QByteArrayLiteral("{\"prompts_version\":\"test\"}"));
}

void TstOrtSession::promptsLookupMatchesExactJsonResource()
{
    QCOMPARE(ortLoadModelBytes(QStringLiteral("/no/such/dir/screen_prompts.json"), "screen_prompts.json"),
             QByteArrayLiteral("{\"prompts_version\":\"test\"}"));
}

QTEST_MAIN(TstOrtSession)
#include "tst_ort_session.moc"
