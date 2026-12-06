#include "TpNoModalDialogs.h"

#include <QtTest>

#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QTemporaryDir>

#include "PackReader.h"

class TstPackReader : public QObject
{
    Q_OBJECT

private slots:
    void parseAcceptsAnObject();
    void parseRejectsInvalidJson();
    void parseRejectsANonObject();
    void loadReadsAFile();
    void loadNamesAMissingFile();
    void loadNamesAnUnreadablePath();
    void shippedReadsTheResource();
    void shippedNamesAMissingResource();
};

void TstPackReader::parseAcceptsAnObject()
{
    const PackRead read = PackReader::parse(QByteArrayLiteral("{\"pack_version\":\"test\"}"));
    QVERIFY(read.ok());
    QCOMPARE(read.document.object().value(QStringLiteral("pack_version")).toString(),
             QStringLiteral("test"));
    QVERIFY(PackReader::parse(QByteArrayLiteral("{}")).ok());
}

void TstPackReader::parseRejectsInvalidJson()
{
    const PackRead read = PackReader::parse(QByteArrayLiteral("{"));
    QVERIFY(!read.ok());
    QVERIFY(read.error.startsWith(QStringLiteral("invalid JSON: ")));
    QVERIFY(read.document.isNull());
    QVERIFY(!PackReader::parse(QByteArray()).ok());
}

void TstPackReader::parseRejectsANonObject()
{
    const PackRead array = PackReader::parse(QByteArrayLiteral("[1]"));
    QVERIFY(!array.ok());
    QCOMPARE(array.error, QStringLiteral("pack is not a JSON object"));
    // Qt's parser refuses a bare top-level null before the object check can
    // see it, so the refusal is named by the parser, not by this reader.
    const PackRead nullDoc = PackReader::parse(QByteArrayLiteral("null"));
    QVERIFY(!nullDoc.ok());
    QVERIFY(!nullDoc.error.isEmpty());
    QVERIFY(nullDoc.document.isNull());
}

void TstPackReader::loadReadsAFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("pack.json"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArrayLiteral("{\"n\":1}"));
    file.close();
    const PackRead read = PackReader::load(path);
    QVERIFY(read.ok());
    QCOMPARE(read.document.object().value(QStringLiteral("n")).toInt(), 1);
}

void TstPackReader::loadNamesAMissingFile()
{
    const QString path = QStringLiteral("/no/such/tripplanner-pack.json");
    const PackRead read = PackReader::load(path);
    QVERIFY(!read.ok());
    QCOMPARE(read.error, QStringLiteral("pack file is missing: ") + path);
}

void TstPackReader::loadNamesAnUnreadablePath()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const PackRead read = PackReader::load(dir.path());
    QVERIFY(!read.ok());
    QCOMPARE(read.error, QStringLiteral("pack file is unreadable: ") + dir.path());
}

void TstPackReader::shippedReadsTheResource()
{
    Q_INIT_RESOURCE(packreadertest);
    const PackRead read = PackReader::shipped(
        QStringLiteral(":/pack-reader-test/sample.json"));
    QVERIFY2(read.ok(), qPrintable(read.error));
    QCOMPARE(read.document.object().value(QStringLiteral("ok")).toBool(), true);
}

void TstPackReader::shippedNamesAMissingResource()
{
    const QString path = QStringLiteral(":/pack-reader-test/missing.json");
    const PackRead read = PackReader::shipped(path);
    QVERIFY(!read.ok());
    QCOMPARE(read.error, QStringLiteral("pack file is missing: ") + path);
}

QTEST_MAIN(TstPackReader)
#include "tst_pack_reader.moc"
