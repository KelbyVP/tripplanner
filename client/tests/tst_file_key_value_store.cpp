#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QTemporaryDir>

#include "store/FileKeyValueStore.h"

class TstFileKeyValueStore : public QObject
{
    Q_OBJECT

private slots:
    void aMissingKeyIsNotFound();
    void anEmptyKeyIsRefused();
    void aPathThatCannotBeWrittenIsReported();
};

void TstFileKeyValueStore::aMissingKeyIsNotFound()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileKeyValueStore store(dir.filePath(QStringLiteral("secrets.json")));
    const kvp::Result<QString> missing = store.value(QStringLiteral("nope"));
    QVERIFY(!missing.ok());
    QVERIFY(missing.error().message.contains(QStringLiteral("nope")));
}

void TstFileKeyValueStore::anEmptyKeyIsRefused()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileKeyValueStore store(dir.filePath(QStringLiteral("secrets.json")));
    const kvp::Result<void> refused = store.setValue(QString(), QStringLiteral("x"));
    QVERIFY(!refused.ok());
}

void TstFileKeyValueStore::aPathThatCannotBeWrittenIsReported()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FileKeyValueStore store(dir.path());
    const kvp::Result<void> wrote = store.setValue(QStringLiteral("k"), QStringLiteral("v"));
    QVERIFY(!wrote.ok());
    QVERIFY(wrote.error().message.contains(dir.path()));
}

QTEST_MAIN(TstFileKeyValueStore)
#include "tst_file_key_value_store.moc"
