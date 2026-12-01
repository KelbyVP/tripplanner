#include "TpNoModalDialogs.h"

#include <QtTest>

#include "faces/YunetDecode.h"

class TstYunetDecode : public QObject
{
    Q_OBJECT

private slots:
    void scoreFloorKeepsTheBoundary();
    void nmsKeepsAnEqualOverlap();
    void sizesAreTheSharedSpec();
};

void TstYunetDecode::scoreFloorKeepsTheBoundary()
{
    QVERIFY(yunetScoreKeeps(kYunetScoreFloor));
    QVERIFY(yunetScoreKeeps(kYunetScoreFloor + 0.01f));
    QVERIFY(!yunetScoreKeeps(kYunetScoreFloor - 0.01f));
}

void TstYunetDecode::nmsKeepsAnEqualOverlap()
{
    QVERIFY(!yunetNmsSuppresses(kYunetNmsIou));
    QVERIFY(yunetNmsSuppresses(kYunetNmsIou + 0.01f));
    QVERIFY(!yunetNmsSuppresses(0.f));
}

void TstYunetDecode::sizesAreTheSharedSpec()
{
    QCOMPARE(kYunetInput, 320);
    QCOMPARE(kSfaceEdge, 112);
    QCOMPARE(kSfaceDim, 128);
}

QTEST_MAIN(TstYunetDecode)
#include "tst_yunet_decode.moc"
