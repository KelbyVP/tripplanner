// The settings stores and the one resolver of writable locations.
//
// QSettingsStore is the production store; MemorySettingsStore is what every other
// suite hands a view model, so the two have to answer alike. Nothing here touches
// the registry or the user's real profile: QSettings is pointed at a temporary
// INI folder and QStandardPaths runs in test mode.

#include "TpNoModalDialogs.h"

#include <QCoreApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include "AppPaths.h"
#include "ISettingsStore.h"

class TstSettingsStore : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void unresolvedPathsFollowTheCurrentAnswer();
    void resolvedPathsStayWhereTheyWereResolved();

    void memoryStoreReturnsTheFallbackForAnUnsetKey();
    void memoryStoreReturnsWhatWasSet();
    void memoryStoreOverwritesAKey();

    void namedStoreRoundTripsAValueAndRemovesIt();
    void defaultStoreRoundTripsAValueAndRemovesIt();

private:
    QTemporaryDir m_settingsDir;
};

void TstSettingsStore::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    // Off Windows the native format is a file too, and goes to the same folder.
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, m_settingsDir.path());
    QCoreApplication::setOrganizationName(QStringLiteral("TpSettingsStoreOrg"));
    QCoreApplication::setApplicationName(QStringLiteral("TpSettingsStoreApp"));
}

void TstSettingsStore::cleanupTestCase()
{
    // On Windows a named store is the registry, whatever the default format is.
    // Leave nothing of this suite behind there.
    QSettings(QStringLiteral("TpNamedOrg"), QStringLiteral("TpNamedApp")).clear();
#ifdef Q_OS_WIN
    QSettings(QStringLiteral("HKEY_CURRENT_USER\\Software"), QSettings::NativeFormat)
        .remove(QStringLiteral("TpNamedOrg"));
#endif
}

void TstSettingsStore::unresolvedPathsFollowTheCurrentAnswer()
{
    QCoreApplication::setApplicationName(QStringLiteral("TpFirst"));
    QCOMPARE(AppPaths::appData(),
             QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QCOMPARE(AppPaths::cache(), QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
    QCOMPARE(AppPaths::temp(), QStandardPaths::writableLocation(QStandardPaths::TempLocation));
    const QString first = AppPaths::appData();

    QCoreApplication::setApplicationName(QStringLiteral("TpSecond"));
    QVERIFY(AppPaths::appData() != first);
    QVERIFY(AppPaths::appData().contains(QStringLiteral("TpSecond")));
}

void TstSettingsStore::resolvedPathsStayWhereTheyWereResolved()
{
    QCoreApplication::setApplicationName(QStringLiteral("TpResolved"));
    AppPaths::resolve();
    const QString appData = AppPaths::appData();
    const QString cache = AppPaths::cache();
    const QString temp = AppPaths::temp();
    QVERIFY(appData.contains(QStringLiteral("TpResolved")));
    QVERIFY(cache.contains(QStringLiteral("TpResolved")));
    QVERIFY(!temp.isEmpty());

    // A later change of application name no longer moves them.
    QCoreApplication::setApplicationName(QStringLiteral("TpMoved"));
    QVERIFY(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) != appData);
    QCOMPARE(AppPaths::appData(), appData);
    QCOMPARE(AppPaths::cache(), cache);
    QCOMPARE(AppPaths::temp(), temp);
    QCoreApplication::setApplicationName(QStringLiteral("TpSettingsStoreApp"));
}

void TstSettingsStore::memoryStoreReturnsTheFallbackForAnUnsetKey()
{
    const MemorySettingsStore store;
    QVERIFY(!store.value(QStringLiteral("nothing")).isValid());
    QCOMPARE(store.value(QStringLiteral("nothing"), 7).toInt(), 7);
}

void TstSettingsStore::memoryStoreReturnsWhatWasSet()
{
    MemorySettingsStore store;
    store.setValue(QStringLiteral("skin"), QStringLiteral("programme"));
    store.setValue(QStringLiteral("count"), 3);
    QCOMPARE(store.value(QStringLiteral("skin")).toString(), QStringLiteral("programme"));
    QCOMPARE(store.value(QStringLiteral("count"), 0).toInt(), 3);
}

void TstSettingsStore::memoryStoreOverwritesAKey()
{
    MemorySettingsStore store;
    store.setValue(QStringLiteral("k"), 1);
    store.setValue(QStringLiteral("k"), 2);
    QCOMPARE(store.value(QStringLiteral("k")).toInt(), 2);
}

void TstSettingsStore::namedStoreRoundTripsAValueAndRemovesIt()
{
    QSettingsStore store(QStringLiteral("TpNamedOrg"), QStringLiteral("TpNamedApp"));
    QCOMPARE(store.value(QStringLiteral("k"), QStringLiteral("none")).toString(),
             QStringLiteral("none"));
    store.setValue(QStringLiteral("k"), QStringLiteral("kept"));
    QCOMPARE(store.value(QStringLiteral("k")).toString(), QStringLiteral("kept"));
    // A second handle on the same org and app sees it: it is on disk, not in the object.
    const QSettingsStore again(QStringLiteral("TpNamedOrg"), QStringLiteral("TpNamedApp"));
    QCOMPARE(again.value(QStringLiteral("k")).toString(), QStringLiteral("kept"));
    store.remove(QStringLiteral("k"));
    QVERIFY(!store.value(QStringLiteral("k")).isValid());
}

void TstSettingsStore::defaultStoreRoundTripsAValueAndRemovesIt()
{
    QSettingsStore store;
    QCOMPARE(store.value(QStringLiteral("d"), 5).toInt(), 5);
    store.setValue(QStringLiteral("d"), 9);
    QCOMPARE(store.value(QStringLiteral("d")).toInt(), 9);
    store.remove(QStringLiteral("d"));
    QVERIFY(!store.value(QStringLiteral("d")).isValid());
}

QTEST_MAIN(TstSettingsStore)
#include "tst_settings_store.moc"