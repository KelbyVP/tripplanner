#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>

#include "memories/BannerPolicy.h"

class TstBannerPolicy : public QObject
{
    Q_OBJECT

private slots:
    void zeroPendingIsHidden();
    void firstSightingShows();
    void dismissSameDayHides();
    void sameCountNextDayStaysHidden();
    void growthNextDayShows();
    void sameDayGrowthStaysHidden();
    void invalidTodayIsHidden();
};

void TstBannerPolicy::zeroPendingIsHidden()
{
    BannerPolicy policy;
    QVERIFY(!policy.shouldShow(QDate(2026, 10, 1), 0, QDate(), 0));
}

void TstBannerPolicy::firstSightingShows()
{
    BannerPolicy policy;
    QVERIFY(policy.shouldShow(QDate(2026, 10, 1), 3, QDate(), 0));
}

void TstBannerPolicy::dismissSameDayHides()
{
    BannerPolicy policy;
    QVERIFY(!policy.shouldShow(QDate(2026, 10, 1), 3, QDate(2026, 10, 1), 3));
}

void TstBannerPolicy::sameCountNextDayStaysHidden()
{
    BannerPolicy policy;
    QVERIFY(!policy.shouldShow(QDate(2026, 10, 2), 3, QDate(2026, 10, 1), 3));
}

void TstBannerPolicy::growthNextDayShows()
{
    BannerPolicy policy;
    QVERIFY(policy.shouldShow(QDate(2026, 10, 2), 5, QDate(2026, 10, 1), 3));
}

void TstBannerPolicy::sameDayGrowthStaysHidden()
{
    BannerPolicy policy;
    QVERIFY(!policy.shouldShow(QDate(2026, 10, 1), 5, QDate(2026, 10, 1), 3));
}

void TstBannerPolicy::invalidTodayIsHidden()
{
    BannerPolicy policy;
    QVERIFY(!policy.shouldShow(QDate(), 3, QDate(), 0));
}

QTEST_MAIN(TstBannerPolicy)
#include "tst_banner_policy.moc"
