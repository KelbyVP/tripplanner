// Model assets and the ONNX Runtime pin. Source-tree files, not qrc.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>

class TstModels : public QObject
{
    Q_OBJECT

private slots:
    void modelsDirectoryExists();
    void threeModelsAndProbeImageExist();
    void eachAssetSha256Matches();
    void cmakeNamesEachOfTheFourFiles();
    void cmakePinsOnnxRuntimeVersion();
    void cmakeRecordsWinX64ZipSha256();

private:
    static QString clientRoot();
    static QString modelsDir();
    static QString cmakeListsPath();
};

QString TstModels::clientRoot()
{
    return QStringLiteral(TP_CLIENT_ROOT);
}

QString TstModels::modelsDir()
{
    return QDir(clientRoot()).filePath(QStringLiteral("assets/models"));
}

QString TstModels::cmakeListsPath()
{
    return QDir(clientRoot()).filePath(QStringLiteral("CMakeLists.txt"));
}

void TstModels::modelsDirectoryExists()
{
    QVERIFY(QFileInfo(modelsDir()).isDir());
}

void TstModels::threeModelsAndProbeImageExist()
{
    const QDir dir(modelsDir());
    QVERIFY(dir.exists(QStringLiteral("yunet.onnx")));
    QVERIFY(dir.exists(QStringLiteral("sface.onnx")));
    QVERIFY(dir.exists(QStringLiteral("ocec.onnx")));
    QVERIFY(dir.exists(QStringLiteral("probe_face.jpg")));
}

void TstModels::eachAssetSha256Matches()
{
    const struct {
        const char *name;
        const char *sha256;
    } assets[] = {
        {"yunet.onnx", "8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4"},
        {"sface.onnx", "0ba9fbfa01b5270c96627c4ef784da859931e02f04419c829e83484087c34e79"},
        {"ocec.onnx", "28fdb1b2782d837a998203d0264f076a00dc501f0bc2318315251a2915dd483c"},
        {"probe_face.jpg", "2df824812d492f7dc916fa006bd89ae2e2155f03723faeeb12efdf14983ee179"},
    };

    const QDir dir(modelsDir());
    for (const auto &asset : assets) {
        QFile f(dir.filePath(QString::fromLatin1(asset.name)));
        QVERIFY2(f.open(QIODevice::ReadOnly), asset.name);
        const QByteArray bytes = f.readAll();
        const QString actual = QString::fromLatin1(
            QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
        QCOMPARE(actual, QString::fromLatin1(asset.sha256));
    }
}

void TstModels::cmakeNamesEachOfTheFourFiles()
{
    QFile f(cmakeListsPath());
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(text.contains("assets/models/yunet.onnx"));
    QVERIFY(text.contains("assets/models/sface.onnx"));
    QVERIFY(text.contains("assets/models/ocec.onnx"));
    QVERIFY(text.contains("assets/models/probe_face.jpg"));
}

void TstModels::cmakePinsOnnxRuntimeVersion()
{
    QFile f(cmakeListsPath());
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(text.contains("set(TP_ONNXRUNTIME_VERSION \"1.20.1\")"));
}

void TstModels::cmakeRecordsWinX64ZipSha256()
{
    QFile f(cmakeListsPath());
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    QVERIFY(text.contains(
        "set(TP_ONNXRUNTIME_WIN_X64_SHA256 \""
        "78d447051e48bd2e1e778bba378bec4ece11191c9e538cf7b2c4a4565e8f5581"));
}

QTEST_MAIN(TstModels)
#include "tst_models.moc"
