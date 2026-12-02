#include "TpNoModalDialogs.h"

#include <QtTest>

#include <QElapsedTimer>
#include <QSemaphore>
#include <QThread>

#include <atomic>
#include <thread>

#include "capture/QtLocationSource.h"

namespace {

class DirectLookup : public QtLocationSource
{
public:
    QString callBase(double lat, double lon) const { return lookupPlace(lat, lon); }
};

class PlaceProbe : public QtLocationSource
{
public:
    PlaceProbe(QSemaphore *entered, QSemaphore *release, QSemaphore *dtorEntered)
        : m_entered(entered)
        , m_release(release)
        , m_dtorEntered(dtorEntered)
    {
    }

    ~PlaceProbe() override { m_dtorEntered->release(); }

    void startLookup() { schedulePlaceLookup(44.65, -63.57); }

    QString lookupPlace(double, double) const override
    {
        QSemaphore *entered = m_entered;
        QSemaphore *gate = m_release;
        entered->release();
        gate->acquire();
        return QStringLiteral("Halifax, NS");
    }

private:
    QSemaphore *m_entered;
    QSemaphore *m_release;
    QSemaphore *m_dtorEntered;
};

} // namespace

class TstQtLocationSource : public QObject
{
    Q_OBJECT

private slots:
    void desktopLookupIsEmpty();
    void placeLookupDoesNotOutliveTheSource();
};

void TstQtLocationSource::desktopLookupIsEmpty()
{
    DirectLookup source;
    QCOMPARE(source.callBase(44.65, -63.57), QString());
}

void TstQtLocationSource::placeLookupDoesNotOutliveTheSource()
{
    QSemaphore entered;
    QSemaphore release;
    QSemaphore dtorEntered;
    {
        PlaceProbe probe(&entered, &release, &dtorEntered);
        probe.startLookup();
        QVERIFY(entered.tryAcquire(1, 2000));
        release.release();
        QTRY_COMPARE_WITH_TIMEOUT(probe.placeName(), QStringLiteral("Halifax, NS"), 2000);
    }

    // Heap semaphores so a detached worker blocked in acquire does not race
    // their destruction when this test fails and returns.
    auto *entered2 = new QSemaphore;
    auto *release2 = new QSemaphore;
    auto *dtorEntered2 = new QSemaphore;
    std::atomic<bool> deleteDone{false};
    auto *probe = new PlaceProbe(entered2, release2, dtorEntered2);
    probe->startLookup();
    QVERIFY(entered2->tryAcquire(1, 2000));

    std::thread killer([&] {
        delete probe;
        deleteDone.store(true);
    });

    QVERIFY(dtorEntered2->tryAcquire(1, 2000));
    QElapsedTimer timer;
    timer.start();
    while (!deleteDone.load() && timer.elapsed() < 250)
        QThread::msleep(10);

    if (deleteDone.load()) {
        killer.join();
        QFAIL("the location source was destroyed while its place lookup still ran");
    }

    release2->release();
    killer.join();
    QVERIFY(deleteDone.load());
    delete entered2;
    delete release2;
    delete dtorEntered2;
}

QTEST_MAIN(TstQtLocationSource)
#include "tst_qt_location_source.moc"
