#include "TpNoModalDialogs.h"

#include <QtTest>

#include "TravelRoutePins.h"

// The flight route map paints its pins from this rule: the first and last stop
// sit 32 px in from each edge and the stops between share the rest evenly.
class TstTravelRoutePins : public QObject
{
    Q_OBJECT

private slots:
    void aLoneStopSitsInTheMiddle();
    void noStopsAlsoSitsInTheMiddle();
    void twoStopsSitThirtyTwoPixelsInFromEachEdge();
    void stopsBetweenAreSpacedEvenly();
};

void TstTravelRoutePins::aLoneStopSitsInTheMiddle()
{
    QCOMPARE(TravelRoutePins::pinX(0, 1, 400.0), 200.0);
}

void TstTravelRoutePins::noStopsAlsoSitsInTheMiddle()
{
    QCOMPARE(TravelRoutePins::pinX(0, 0, 300.0), 150.0);
}

void TstTravelRoutePins::twoStopsSitThirtyTwoPixelsInFromEachEdge()
{
    QCOMPARE(TravelRoutePins::pinX(0, 2, 400.0), 32.0);
    QCOMPARE(TravelRoutePins::pinX(1, 2, 400.0), 368.0);
}

void TstTravelRoutePins::stopsBetweenAreSpacedEvenly()
{
    // Four stops over 364 px: 300 usable, 100 px apart.
    QCOMPARE(TravelRoutePins::pinX(0, 4, 364.0), 32.0);
    QCOMPARE(TravelRoutePins::pinX(1, 4, 364.0), 132.0);
    QCOMPARE(TravelRoutePins::pinX(2, 4, 364.0), 232.0);
    QCOMPARE(TravelRoutePins::pinX(3, 4, 364.0), 332.0);
}

QTEST_MAIN(TstTravelRoutePins)
#include "tst_travel_route_pins.moc"