// LastDateStore is the Client executor for the painted Today date. Feature
// folders must not name QSettings (keel storage_pattern).
#include <QtTest>
#include <QSettings>

#include "LastDateStore.h"

class TstLastDateStore : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void saveThenLoadRoundTrips();
    void loadEmptyReturnsInvalid();
    void saveInvalidIsNoOp();
};

void TstLastDateStore::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("LastDateStoreTest"));
}

void TstLastDateStore::init()
{
    QSettings().clear();
}

void TstLastDateStore::saveThenLoadRoundTrips()
{
    const QDate day(2026, 9, 28);
    LastDateStore::save(day);
    QCOMPARE(LastDateStore::load(), day);
}

void TstLastDateStore::loadEmptyReturnsInvalid()
{
    QVERIFY(!LastDateStore::load().isValid());
}

void TstLastDateStore::saveInvalidIsNoOp()
{
    LastDateStore::save(QDate(2026, 10, 1));
    LastDateStore::save(QDate());
    QCOMPARE(LastDateStore::load(), QDate(2026, 10, 1));
}

QTEST_MAIN(TstLastDateStore)
#include "tst_last_date_store.moc"
