// Brief 17. PackViewModel paints last-good, splits reasons, and never names a channel.
#include "TpNoModalDialogs.h"
#include "SessionInstall.h"

#include <QtTest>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>

#include "PackItemStore.h"
#include "PackViewModel.h"
#include "fake/FakeTripRepository.h"
#include <QTemporaryDir>

class TstPackViewModel : public QObject
{
    Q_OBJECT

private slots:
    void createCallsAttachOnce();
    void emptyPlateIsFiveWords();
    void createWithoutAttachStaysEmpty();
    void includeLinesBindNameCountPacked();
    void emptyReasonHidesWhyLead();
    void reasonSplitsAtTwelveWords();
    void canEditFalseDoesNotWrite();
    void writeMessageEmptyAtRest();
    void firstPaintHappensBeforeRefresh();
    void sourceHasNoForbiddenIncludes();
    void emptyPlanWithNoLinesIsFiveWords();
    void gapBannerSingularAndPlural();
    void switchTravelerPicksTheOtherPlan();
    void whyAndLeaveToggle();
    void wornLineStaysPacked();
    void canEditWritesThrough();
    void modelsRejectInvalidIndexes();
    void switchTravelerNoOpWhenOtherIdsAreEmpty();
    void sameCategoryAndNameSortsByItemId();
    void customPackItemsPersistToggleAndIsolatePerTrip();
};

namespace {

int g_attachCalls = 0;

void markAttach(QObject *object)
{
    if (qobject_cast<PackViewModel *>(object))
        ++g_attachCalls;
}

QJsonObject includeLine(const QString &id, const QString &name, const QString &reason,
                        int covers)
{
    QJsonObject line;
    line.insert(QStringLiteral("item_id"), id);
    line.insert(QStringLiteral("name"), name);
    line.insert(QStringLiteral("category"), QStringLiteral("jacket"));
    line.insert(QStringLiteral("decision"), QStringLiteral("include"));
    line.insert(QStringLiteral("reason"), reason);
    QJsonArray ids;
    for (int i = 0; i < covers; ++i)
        ids.append(QStringLiteral("occ%1").arg(i));
    line.insert(QStringLiteral("covers_occasion_ids"), ids);
    return line;
}

QJsonObject planWith(const QJsonArray &lines, const QJsonArray &leave = {},
                     const QJsonArray &gaps = {})
{
    QJsonObject plan;
    plan.insert(QStringLiteral("status"), QStringLiteral("active"));
    QJsonObject user;
    user.insert(QStringLiteral("display_name"), QStringLiteral("Kelby"));
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t1"));
    traveler.insert(QStringLiteral("user"), user);
    plan.insert(QStringLiteral("traveler"), traveler);
    plan.insert(QStringLiteral("lines"), lines);
    plan.insert(QStringLiteral("leave_out"), leave);
    plan.insert(QStringLiteral("gaps"), gaps);
    return plan;
}

int words(const QString &text)
{
    return text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).size();
}

} // namespace

void TstPackViewModel::createCallsAttachOnce()
{
    SessionInstall::arm(&markAttach);
    PackViewModel *vm = PackViewModel::create(nullptr, nullptr);
    QCOMPARE(g_attachCalls, 1);
    QVERIFY(vm->isEmpty());
    PackViewModel::create(nullptr, nullptr);
    QCOMPARE(g_attachCalls, 1);
}

void TstPackViewModel::emptyPlateIsFiveWords()
{
    PackViewModel vm(nullptr);
    QVERIFY(vm.isEmpty());
    QCOMPARE(vm.emptyLine(), QStringLiteral("No plan on the server."));
    QCOMPARE(words(vm.emptyLine()), 5);
}

void TstPackViewModel::createWithoutAttachStaysEmpty()
{
    PackViewModel *vm = PackViewModel::create(nullptr, nullptr);
    QVERIFY(vm->isEmpty());
}

void TstPackViewModel::includeLinesBindNameCountPacked()
{
    FakeTripRepository fake;
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Navy blazer"),
                             QStringLiteral("Navy blazer for evenings."), 8));
    QJsonObject shoes = includeLine(QStringLiteral("i0"), QStringLiteral("Derby"),
                                    QStringLiteral("Walking."), 1);
    shoes.insert(QStringLiteral("category"), QStringLiteral("shoes"));
    lines.append(shoes);
    lines.append(includeLine(QStringLiteral("i2"), QStringLiteral("Zed coat"),
                             QStringLiteral("Evenings."), 1));
    QJsonObject plan = planWith(lines);
    plan.insert(QStringLiteral("traveler"), QStringLiteral("t-str"));
    QJsonArray plans;
    plans.append(plan);
    fake.setPackingPlans(plans);
    fake.setPackingItemStates(QJsonObject{{QStringLiteral("i1"), QStringLiteral("packed")}});
    fake.setPackState(QStringLiteral("ready"));
    fake.setChecklistEditor(true);

    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.lines()->rowCount(), 3);
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::NameRole).toString(),
             QStringLiteral("Navy blazer"));
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::CoverCountRole).toInt(),
             8);
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::PackedRole).toBool(),
             true);
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::ReasonRole).toString(),
             QStringLiteral("Navy blazer for evenings."));
    QVERIFY(!vm.lines()->roleNames().isEmpty());
    QVERIFY(!vm.leaveOut()->roleNames().isEmpty());
    QVERIFY(!vm.gaps()->roleNames().isEmpty());
    QCOMPARE(vm.packState(), QStringLiteral("ready"));
    QVERIFY(!vm.isEmpty());
    QVERIFY(vm.canEdit());
}

void TstPackViewModel::emptyReasonHidesWhyLead()
{
    FakeTripRepository fake;
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Hat"), QString(), 1));
    QJsonArray plans;
    plans.append(planWith(lines));
    fake.setPackingPlans(plans);
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::WhyLeadRole).toString(),
             QString());
}

void TstPackViewModel::reasonSplitsAtTwelveWords()
{
    FakeTripRepository fake;
    const QString twenty =
        QStringLiteral("one two three four five six seven eight nine ten eleven twelve "
                       "thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty");
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Coat"), twenty, 1));
    QJsonArray plans;
    plans.append(planWith(lines));
    fake.setPackingPlans(plans);
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::WhyLeadRole).toString(),
             QStringLiteral("one two three four five six seven eight nine ten eleven twelve"));
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::WhyRestRole).toString(),
             QStringLiteral("thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty"));
}

void TstPackViewModel::canEditFalseDoesNotWrite()
{
    FakeTripRepository fake;
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Hat"),
                             QStringLiteral("Sun."), 1));
    QJsonArray plans;
    plans.append(planWith(lines));
    fake.setPackingPlans(plans);
    fake.setChecklistEditor(false);
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(!vm.canEdit());
    vm.setPacked(QStringLiteral("i1"), true);
    QCOMPARE(fake.setPackedCalls, 0);
}

void TstPackViewModel::writeMessageEmptyAtRest()
{
    PackViewModel vm(nullptr);
    QVERIFY(vm.writeMessage().isEmpty());
}

void TstPackViewModel::firstPaintHappensBeforeRefresh()
{
    FakeTripRepository fake;
    fake.holdRefresh = true;
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Hat"),
                             QStringLiteral("Sun hat for the pier."), 1));
    QJsonArray plans;
    plans.append(planWith(lines));
    fake.setPackingPlans(plans);
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.lines()->rowCount(), 1);
    vm.refresh();
    QCOMPARE(fake.refreshPackCalls, 1);
    QCOMPARE(vm.lines()->rowCount(), 1);
}

void TstPackViewModel::sourceHasNoForbiddenIncludes()
{
    QFile header(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/client/PackViewModel.h"));
    QVERIFY(header.open(QIODevice::ReadOnly));
    const QByteArray text = header.readAll();
    QVERIFY(!text.contains("QNetwork"));
    QVERIFY(!text.contains("PackingChannel"));
    QVERIFY(!text.contains("AssetChannel"));
    QVERIFY(text.contains("ITripRepository"));
}

void TstPackViewModel::emptyPlanWithNoLinesIsFiveWords()
{
    FakeTripRepository fake;
    QJsonArray plans;
    plans.append(planWith({}));
    fake.setPackingPlans(plans);
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(vm.isEmpty());
    QCOMPARE(vm.emptyLine(), QStringLiteral("No items in this plan."));
    QCOMPARE(words(vm.emptyLine()), 5);
}

void TstPackViewModel::gapBannerSingularAndPlural()
{
    FakeTripRepository fake;
    QJsonObject gap;
    gap.insert(QStringLiteral("reason"), QStringLiteral("Need a rain shell."));
    QJsonArray gaps;
    gaps.append(gap);
    QJsonArray plans;
    plans.append(planWith({}, {}, gaps));
    fake.setPackingPlans(plans);
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.gapCount(), 1);
    QCOMPARE(vm.gapBanner(), QStringLiteral("1 gap"));
    QCOMPARE(vm.gaps()->data(vm.gaps()->index(0, 0), PackGapModel::ReasonRole).toString(),
             QStringLiteral("Need a rain shell."));
    QCOMPARE(vm.gaps()->data(vm.gaps()->index(0, 0), PackGapModel::WhyLeadRole).toString(),
             QStringLiteral("Need a rain shell."));
    QCOMPARE(vm.gaps()->data(vm.gaps()->index(0, 0), PackGapModel::WhyRestRole).toString(),
             QString());
    QVERIFY(!vm.gaps()->data(vm.gaps()->index(0, 0), Qt::DisplayRole).isValid());
    gaps.append(gap);
    plans = QJsonArray();
    plans.append(planWith({}, {}, gaps));
    fake.setPackingPlans(plans);
    fake.emitChanged();
    QCOMPARE(vm.gapCount(), 2);
    QCOMPARE(vm.gapBanner(), QStringLiteral("2 gaps"));
}

void TstPackViewModel::switchTravelerPicksTheOtherPlan()
{
    FakeTripRepository fake;
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Hat"),
                             QStringLiteral("Sun."), 1));
    QJsonObject a = planWith(lines);
    QJsonObject b = planWith(lines);
    QJsonObject user;
    user.insert(QStringLiteral("display_name"), QStringLiteral("Other"));
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t2"));
    traveler.insert(QStringLiteral("user"), user);
    b.insert(QStringLiteral("traveler"), traveler);
    QJsonObject emptyTraveler = planWith(lines);
    emptyTraveler.insert(QStringLiteral("traveler"), QJsonValue());
    QJsonArray plans;
    plans.append(a);
    plans.append(emptyTraveler);
    plans.append(b);
    fake.setPackingPlans(plans);
    fake.setPackingTravelerId(QStringLiteral("t1"));
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(vm.hasOtherTraveler());
    QCOMPARE(vm.travelerLabel(), QStringLiteral("Kelby"));
    vm.switchTraveler();
    QCOMPARE(fake.setPackTravelerCalls, 2);
    QCOMPARE(vm.travelerLabel(), QStringLiteral("Other"));
}

void TstPackViewModel::whyAndLeaveToggle()
{
    FakeTripRepository fake;
    QJsonObject left;
    left.insert(QStringLiteral("name"), QStringLiteral("Parka"));
    left.insert(QStringLiteral("reason"), QStringLiteral("Too warm for Spain."));
    QJsonArray leave;
    leave.append(left);
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Hat"),
                             QStringLiteral("Sun."), 1));
    QJsonArray plans;
    plans.append(planWith(lines, leave));
    fake.setPackingPlans(plans);
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.leaveLabel(), QStringLiteral("Leave 1"));
    QCOMPARE(vm.takeLabel(), QStringLiteral("Take 1"));
    QVERIFY(!vm.leaveOpen());
    vm.toggleLeave();
    QVERIFY(vm.leaveOpen());
    vm.setLeaveOpen(true);
    QVERIFY(vm.leaveOpen());
    QCOMPARE(vm.leaveOut()->data(vm.leaveOut()->index(0, 0), PackLeaveModel::NameRole)
                 .toString(),
             QStringLiteral("Parka"));
    QCOMPARE(vm.leaveOut()->data(vm.leaveOut()->index(0, 0), PackLeaveModel::ReasonRole)
                 .toString(),
             QStringLiteral("Too warm for Spain."));
    QCOMPARE(vm.leaveOut()->data(vm.leaveOut()->index(0, 0), PackLeaveModel::WhyLeadRole)
                 .toString(),
             QStringLiteral("Too warm for Spain."));
    QCOMPARE(vm.leaveOut()->data(vm.leaveOut()->index(0, 0), PackLeaveModel::WhyRestRole)
                 .toString(),
             QString());
    QVERIFY(!vm.leaveOut()->data(vm.leaveOut()->index(0, 0), Qt::DisplayRole).isValid());
    vm.openWhy(QStringLiteral("lead"), QStringLiteral("rest"));
    QCOMPARE(vm.whyLead(), QStringLiteral("lead"));
    QCOMPARE(vm.whyRest(), QStringLiteral("rest"));
    vm.openWhy(QStringLiteral("lead"), QStringLiteral("rest"));
    vm.closeWhy();
    QVERIFY(vm.whyLead().isEmpty());
    vm.closeWhy();
    QVERIFY(vm.fixtureBanner().isEmpty());
}

void TstPackViewModel::wornLineStaysPacked()
{
    FakeTripRepository fake;
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Shirt"),
                             QStringLiteral("Days."), 1));
    QJsonObject skip;
    skip.insert(QStringLiteral("item_id"), QStringLiteral("x"));
    skip.insert(QStringLiteral("name"), QStringLiteral("Skip"));
    skip.insert(QStringLiteral("decision"), QStringLiteral("leave"));
    lines.append(skip);
    QJsonArray plans;
    plans.append(planWith(lines));
    fake.setPackingPlans(plans);
    fake.setPackingItemStates(QJsonObject{{QStringLiteral("i1"), QStringLiteral("worn")}});
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.lines()->rowCount(), 1);
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::WornRole).toBool(),
             true);
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::PackedRole).toBool(),
             true);
}

void TstPackViewModel::canEditWritesThrough()
{
    FakeTripRepository fake;
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Hat"),
                             QStringLiteral("Sun."), 1));
    QJsonArray plans;
    plans.append(planWith(lines));
    fake.setPackingPlans(plans);
    fake.setChecklistEditor(true);
    fake.setPackWriteMessage(QStringLiteral("The server refused that."));
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(vm.canEdit());
    QCOMPARE(vm.writeMessage(), QStringLiteral("The server refused that."));
    vm.setPacked(QStringLiteral("i1"), true);
    QCOMPARE(fake.setPackedCalls, 1);
    QCOMPARE(fake.lastPackedId, QStringLiteral("i1"));
    QVERIFY(fake.lastPacked);
    vm.setTripRepository(nullptr);
    QVERIFY(vm.isEmpty());
    vm.switchTraveler();
    vm.setPacked(QStringLiteral("i1"), true);
    QCOMPARE(fake.setPackedCalls, 1);
}

void TstPackViewModel::modelsRejectInvalidIndexes()
{
    PackLineModel lines;
    QCOMPARE(lines.rowCount(), 0);
    QVERIFY(!lines.data(QModelIndex(), PackLineModel::NameRole).isValid());
    PackLeaveModel leave;
    QVERIFY(!leave.data(QModelIndex(), PackLeaveModel::NameRole).isValid());
    PackGapModel gaps;
    QVERIFY(!gaps.data(QModelIndex(), PackGapModel::ReasonRole).isValid());
    PackLineView row;
    row.name = QStringLiteral("Hat");
    lines.setRows({row});
    QVERIFY(!lines.data(lines.index(0, 0), Qt::DisplayRole).isValid());
    QCOMPARE(lines.data(lines.index(0, 0), PackLineModel::ItemIdRole).toString(),
             QString());
}

void TstPackViewModel::switchTravelerNoOpWhenOtherIdsAreEmpty()
{
    FakeTripRepository fake;
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Hat"),
                             QStringLiteral("Sun."), 1));
    QJsonObject emptyTraveler = planWith(lines);
    emptyTraveler.insert(QStringLiteral("traveler"), QJsonValue());
    QJsonArray plans;
    plans.append(planWith(lines));
    plans.append(emptyTraveler);
    fake.setPackingPlans(plans);
    fake.setPackingTravelerId(QStringLiteral("t1"));
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(vm.hasOtherTraveler());
    const int before = fake.setPackTravelerCalls;
    vm.switchTraveler();
    QCOMPARE(fake.setPackTravelerCalls, before);
}

void TstPackViewModel::sameCategoryAndNameSortsByItemId()
{
    FakeTripRepository fake;
    QJsonArray lines;
    lines.append(includeLine(QStringLiteral("i2"), QStringLiteral("Hat"),
                             QStringLiteral("Sun."), 1));
    lines.append(includeLine(QStringLiteral("i1"), QStringLiteral("Hat"),
                             QStringLiteral("Sun."), 1));
    QJsonArray plans;
    plans.append(planWith(lines));
    fake.setPackingPlans(plans);
    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.lines()->rowCount(), 2);
    QCOMPARE(vm.lines()->data(vm.lines()->index(0, 0), PackLineModel::ItemIdRole).toString(),
             QStringLiteral("i1"));
    QCOMPARE(vm.lines()->data(vm.lines()->index(1, 0), PackLineModel::ItemIdRole).toString(),
             QStringLiteral("i2"));
}

void TstPackViewModel::customPackItemsPersistToggleAndIsolatePerTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString dbFile = dir.filePath(QStringLiteral("pack_items.sqlite"));

    PackItemStore store;
    store.setStoragePath(dbFile);
    store.clear();

    FakeTripRepository fake;
    fake.setChecklistEditor(false);

    PackViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    vm.setCustomStore(&store);
    vm.setActiveTripId(QStringLiteral("trp000000000001"));

    QVERIFY(vm.isEmpty());
    QCOMPARE(vm.emptyLine(), QStringLiteral("No plan on the server."));

    const QString item1 = vm.addCustomItem(QStringLiteral("Trail Runners"), QStringLiteral("shoes"));
    const QString item2 = vm.addCustomItem(QStringLiteral("Passport"), QStringLiteral("essential"));
    QVERIFY(!item1.isEmpty());
    QVERIFY(!item2.isEmpty());

    QVERIFY(!vm.isEmpty());
    QVERIFY(vm.canEdit());
    QCOMPARE(vm.lines()->rowCount(), 2);
    QCOMPARE(vm.takeLabel(), QStringLiteral("Take 2"));

    vm.setPacked(item2, true);
    QCOMPARE(fake.setPackedCalls, 0);

    bool sawPackedPassport = false;
    for (int i = 0; i < vm.lines()->rowCount(); ++i) {
        const QModelIndex idx = vm.lines()->index(i, 0);
        if (vm.lines()->data(idx, PackLineModel::ItemIdRole).toString() == item2)
            sawPackedPassport = vm.lines()->data(idx, PackLineModel::PackedRole).toBool();
    }
    QVERIFY(sawPackedPassport);

    // Reload store from WAL SQLite to prove durability
    PackItemStore reloaded;
    reloaded.setStoragePath(dbFile);
    QCOMPARE(reloaded.forTrip(QStringLiteral("trp000000000001")).size(), 2);

    // Switching to another trip isolates custom items
    vm.setActiveTripId(QStringLiteral("trp000000000002"));
    QVERIFY(vm.isEmpty());

    vm.setActiveTripId(QStringLiteral("trp000000000001"));
    QCOMPARE(vm.lines()->rowCount(), 2);
    vm.removeCustomItem(item1);
    QCOMPARE(vm.lines()->rowCount(), 1);
}

QTEST_MAIN(TstPackViewModel)
#include "tst_pack_view_model.moc"
