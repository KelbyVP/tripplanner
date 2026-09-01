// Brief 17 K17. Zero-gap plan at rest is at most 14 ViewModel chrome words.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>

#include "PackViewModel.h"
#include "fake/FakeTripRepository.h"

class TstPackChrome : public QObject
{
    Q_OBJECT

private slots:
    void zeroGapPlanIsAtMostFourteenChromeWords();
    void emptyLineIsFiveWords();
};

namespace {

int words(const QString &text)
{
    if (text.trimmed().isEmpty())
        return 0;
    return text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).size();
}

QJsonObject line()
{
    QJsonObject row;
    row.insert(QStringLiteral("item_id"), QStringLiteral("i1"));
    row.insert(QStringLiteral("name"), QStringLiteral("Navy blazer"));
    row.insert(QStringLiteral("category"), QStringLiteral("jacket"));
    row.insert(QStringLiteral("decision"), QStringLiteral("include"));
    row.insert(QStringLiteral("reason"),
               QStringLiteral("Navy blazer for eight evening occasions."));
    QJsonArray covers;
    covers.append(QStringLiteral("o1"));
    row.insert(QStringLiteral("covers_occasion_ids"), covers);
    return row;
}

} // namespace

void TstPackChrome::zeroGapPlanIsAtMostFourteenChromeWords()
{
    FakeTripRepository fake;
    QJsonObject plan;
    plan.insert(QStringLiteral("status"), QStringLiteral("active"));
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t1"));
    QJsonObject user;
    user.insert(QStringLiteral("display_name"), QStringLiteral("Kelby"));
    traveler.insert(QStringLiteral("user"), user);
    plan.insert(QStringLiteral("traveler"), traveler);
    QJsonArray lines;
    lines.append(line());
    plan.insert(QStringLiteral("lines"), lines);
    plan.insert(QStringLiteral("leave_out"), QJsonArray());
    plan.insert(QStringLiteral("gaps"), QJsonArray());
    QJsonArray plans;
    plans.append(plan);
    fake.setPackingPlans(plans);
    fake.setPackState(QStringLiteral("ready"));

    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    const int count = words(vm.takeLabel()) + words(vm.leaveLabel())
        + words(vm.gapBanner()) + words(vm.travelerLabel())
        + words(vm.fixtureBanner()) + words(vm.writeMessage())
        + words(vm.emptyLine());
    QVERIFY(count <= 14);
    QVERIFY(vm.writeMessage().isEmpty());
    QVERIFY(vm.gapBanner().isEmpty());
}

void TstPackChrome::emptyLineIsFiveWords()
{
    PackViewModel vm(nullptr);
    QCOMPARE(words(vm.emptyLine()), 5);
}

QTEST_MAIN(TstPackChrome)
#include "tst_pack_chrome.moc"
