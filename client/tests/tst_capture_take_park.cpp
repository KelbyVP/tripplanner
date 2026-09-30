#include "TpNoModalDialogs.h"

#include <QtTest>

#include "capture/CaptureTakePark.h"

class TstCaptureTakePark : public QObject
{
    Q_OBJECT

private slots:
    void firstFinishWritesTheTake();
    void parkedStopFinishesAfterAnEarlierHarvest();
    void secondStoppedAfterFinishIsIgnored();
    void parkedStopBeforeAnyHarvestFinishes();
};

void TstCaptureTakePark::firstFinishWritesTheTake()
{
    QVERIFY(finishParkedTake(false, false));
}

void TstCaptureTakePark::parkedStopFinishesAfterAnEarlierHarvest()
{
    QVERIFY2(finishParkedTake(true, true),
             "a parked stop must finish even when harvested is already set");
}

void TstCaptureTakePark::secondStoppedAfterFinishIsIgnored()
{
    QVERIFY(!finishParkedTake(true, false));
}

void TstCaptureTakePark::parkedStopBeforeAnyHarvestFinishes()
{
    QVERIFY(finishParkedTake(false, true));
}

QTEST_MAIN(TstCaptureTakePark)
#include "tst_capture_take_park.moc"
