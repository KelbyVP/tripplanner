#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QSignalSpy>
#include <QVariantList>
#include <QVariantMap>

#include "../TravelItemEditor.h"
#include "../TravelItemForm.h"
#include "../TravelItemStore.h"
#include "../TravelItemViewModel.h"

namespace {

QVariantMap flightItem()
{
    QVariantMap leg;
    leg.insert(QStringLiteral("legIndex"), 1);
    leg.insert(QStringLiteral("departureAirport"), QStringLiteral("SNA"));
    QVariantMap item;
    item.insert(QStringLiteral("id"), QStringLiteral("f1"));
    item.insert(QStringLiteral("date"), QStringLiteral("2026-09-23"));
    item.insert(QStringLiteral("itemType"), QStringLiteral("flight"));
    item.insert(QStringLiteral("travelerId"), QStringLiteral("kelby"));
    item.insert(QStringLiteral("legs"), QVariantList{leg});
    item.insert(QStringLiteral("airline"), QStringLiteral("Delta"));
    item.insert(QStringLiteral("flightNumber"), QStringLiteral("1422"));
    item.insert(QStringLiteral("departureAirport"), QStringLiteral("SNA"));
    item.insert(QStringLiteral("departureTime"), QStringLiteral("06:30"));
    item.insert(QStringLiteral("arrivalAirport"), QStringLiteral("JFK"));
    item.insert(QStringLiteral("arrivalTime"), QStringLiteral("17:15"));
    item.insert(QStringLiteral("seat"), QStringLiteral("14A"));
    item.insert(QStringLiteral("confirmation"), QStringLiteral("CONF1"));
    item.insert(QStringLiteral("notes"), QStringLiteral("window"));
    item.insert(QStringLiteral("hotelName"), QStringLiteral("Inn"));
    item.insert(QStringLiteral("address"), QStringLiteral("1 Pier"));
    item.insert(QStringLiteral("endDate"), QStringLiteral("2026-09-26"));
    return item;
}

} // namespace

class TstTravelItemForm : public QObject
{
    Q_OBJECT

private slots:
    void partnersSwapWithinAPairAndDefaultToJill();
    void beginNewTakesTheArgumentsAndClearsEveryField();
    void beginNewFallsBackToFlightAndAll();
    void beginEditLoadsEveryField();
    void beginEditWithoutLegsShowsTheManualFields();
    void beginEditWithoutATypeIsAFlight();
    void beginEditWithoutAnIdChangesNothing();
    void beginCloneHandsTheItemToThePartnerWithoutItsSeat();
    void beginCloneWithoutAnIdChangesNothing();
    void anEditAfterACloneIsNoLongerACloneOfAnything();
    void aFlightWithoutLegsSavesOneManualLeg();
    void aFlightWithLegsKeepsThem();
    void aHotelSavesItsStayAndAddress();
    void aMissingTravelModelSavesNothing();
};

void TstTravelItemForm::partnersSwapWithinAPairAndDefaultToJill()
{
    QCOMPARE(TravelItemForm::partnerOf(QStringLiteral("kelby")), QStringLiteral("jill"));
    QCOMPARE(TravelItemForm::partnerOf(QStringLiteral("jill")), QStringLiteral("kelby"));
    QCOMPARE(TravelItemForm::partnerOf(QStringLiteral("clint")), QStringLiteral("dawnell"));
    QCOMPARE(TravelItemForm::partnerOf(QStringLiteral("dawnell")), QStringLiteral("clint"));
    QCOMPARE(TravelItemForm::partnerOf(QStringLiteral("all")), QStringLiteral("jill"));
    QCOMPARE(TravelItemForm::partnerOf(QString()), QStringLiteral("jill"));
}

void TstTravelItemForm::beginNewTakesTheArgumentsAndClearsEveryField()
{
    TravelItemForm form;
    form.beginEdit(flightItem());
    QSignalSpy reset(&form, &TravelItemForm::formReset);
    form.beginNew(QStringLiteral("2026-10-01"), QStringLiteral("hotel"), QStringLiteral("clint"));
    QCOMPARE(reset.count(), 1);
    QCOMPARE(form.itemDate(), QStringLiteral("2026-10-01"));
    QCOMPARE(form.itemType(), QStringLiteral("hotel"));
    QCOMPARE(form.selectedTraveler(), QStringLiteral("clint"));
    QVERIFY(!form.cloning());
    QVERIFY(form.editingId().isEmpty());
    QVERIFY(form.airline().isEmpty());
    QVERIFY(form.flightNumber().isEmpty());
    QVERIFY(form.departureAirport().isEmpty());
    QVERIFY(form.departureTime().isEmpty());
    QVERIFY(form.arrivalAirport().isEmpty());
    QVERIFY(form.arrivalTime().isEmpty());
    QVERIFY(form.seat().isEmpty());
    QVERIFY(form.confirmation().isEmpty());
    QVERIFY(form.notes().isEmpty());
    QVERIFY(form.hotelName().isEmpty());
    QVERIFY(form.address().isEmpty());
    QVERIFY(form.endDate().isEmpty());
    QVERIFY(form.flightLegs().isEmpty());
    QVERIFY(!form.showManualFlightDetails());
}

void TstTravelItemForm::beginNewFallsBackToFlightAndAll()
{
    TravelItemForm form;
    form.beginNew(QStringLiteral("2026-10-01"), QString(), QString());
    QCOMPARE(form.itemType(), QStringLiteral("flight"));
    QCOMPARE(form.selectedTraveler(), QStringLiteral("all"));
}

void TstTravelItemForm::beginEditLoadsEveryField()
{
    TravelItemForm form;
    QSignalSpy reset(&form, &TravelItemForm::formReset);
    form.beginEdit(flightItem());
    QCOMPARE(reset.count(), 1);
    QCOMPARE(form.editingId(), QStringLiteral("f1"));
    QCOMPARE(form.itemDate(), QStringLiteral("2026-09-23"));
    QCOMPARE(form.itemType(), QStringLiteral("flight"));
    QCOMPARE(form.selectedTraveler(), QStringLiteral("kelby"));
    QCOMPARE(form.flightLegs().size(), 1);
    QVERIFY(!form.showManualFlightDetails());
    QCOMPARE(form.airline(), QStringLiteral("Delta"));
    QCOMPARE(form.flightNumber(), QStringLiteral("1422"));
    QCOMPARE(form.departureAirport(), QStringLiteral("SNA"));
    QCOMPARE(form.departureTime(), QStringLiteral("06:30"));
    QCOMPARE(form.arrivalAirport(), QStringLiteral("JFK"));
    QCOMPARE(form.arrivalTime(), QStringLiteral("17:15"));
    QCOMPARE(form.seat(), QStringLiteral("14A"));
    QCOMPARE(form.confirmation(), QStringLiteral("CONF1"));
    QCOMPARE(form.notes(), QStringLiteral("window"));
    QCOMPARE(form.hotelName(), QStringLiteral("Inn"));
    QCOMPARE(form.address(), QStringLiteral("1 Pier"));
    QCOMPARE(form.endDate(), QStringLiteral("2026-09-26"));
    QVERIFY(!form.cloning());
}

void TstTravelItemForm::beginEditWithoutLegsShowsTheManualFields()
{
    QVariantMap item = flightItem();
    item.remove(QStringLiteral("legs"));
    TravelItemForm form;
    form.beginEdit(item);
    QVERIFY(form.flightLegs().isEmpty());
    QVERIFY(form.showManualFlightDetails());
}

void TstTravelItemForm::beginEditWithoutATypeIsAFlight()
{
    QVariantMap item = flightItem();
    item.remove(QStringLiteral("itemType"));
    TravelItemForm form;
    form.beginEdit(item);
    QCOMPARE(form.itemType(), QStringLiteral("flight"));
}

void TstTravelItemForm::beginEditWithoutAnIdChangesNothing()
{
    TravelItemForm form;
    form.beginNew(QStringLiteral("2026-10-01"), QStringLiteral("hotel"), QStringLiteral("clint"));
    QSignalSpy reset(&form, &TravelItemForm::formReset);
    QVariantMap item = flightItem();
    item.remove(QStringLiteral("id"));
    form.beginEdit(item);
    QCOMPARE(reset.count(), 0);
    QCOMPARE(form.itemDate(), QStringLiteral("2026-10-01"));
    QCOMPARE(form.itemType(), QStringLiteral("hotel"));
}

void TstTravelItemForm::beginCloneHandsTheItemToThePartnerWithoutItsSeat()
{
    TravelItemForm form;
    QSignalSpy reset(&form, &TravelItemForm::formReset);
    form.beginClone(flightItem());
    QCOMPARE(reset.count(), 1);
    QVERIFY(form.cloning());
    QVERIFY(form.editingId().isEmpty());
    QCOMPARE(form.selectedTraveler(), QStringLiteral("jill"));
    QVERIFY(form.seat().isEmpty());
    QCOMPARE(form.airline(), QStringLiteral("Delta"));
    QCOMPARE(form.flightNumber(), QStringLiteral("1422"));
}

void TstTravelItemForm::beginCloneWithoutAnIdChangesNothing()
{
    TravelItemForm form;
    QSignalSpy reset(&form, &TravelItemForm::formReset);
    QVariantMap item = flightItem();
    item.remove(QStringLiteral("id"));
    form.beginClone(item);
    QCOMPARE(reset.count(), 0);
    QVERIFY(!form.cloning());
}

void TstTravelItemForm::anEditAfterACloneIsNoLongerACloneOfAnything()
{
    TravelItemForm form;
    form.beginClone(flightItem());
    QVERIFY(form.cloning());
    form.beginEdit(flightItem());
    QVERIFY(!form.cloning());
    QCOMPARE(form.editingId(), QStringLiteral("f1"));
    QCOMPARE(form.seat(), QStringLiteral("14A"));
}

void TstTravelItemForm::aFlightWithoutLegsSavesOneManualLeg()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);
    vm.editor()->save(QStringLiteral("flight"), QStringLiteral("man1"), QStringLiteral("2026-09-23"),
                      QString(), QStringLiteral("kelby"), QStringLiteral("Delta"),
                      QStringLiteral("1422"), QStringLiteral("SNA"), QStringLiteral("06:30"),
                      QStringLiteral("JFK"), QStringLiteral("17:15"), QStringLiteral("CONF1"),
                      QStringLiteral("14A"), QStringLiteral("window"), QString(), QString(),
                      QVariantList());
    const QVariantMap saved = vm.itemById(QStringLiteral("man1"));
    QCOMPARE(saved.value(QStringLiteral("airline")).toString(), QStringLiteral("Delta"));
    const QVariantList legs = saved.value(QStringLiteral("legs")).toList();
    QCOMPARE(legs.size(), 1);
    const QVariantMap leg = legs.first().toMap();
    QCOMPARE(leg.value(QStringLiteral("legIndex")).toInt(), 1);
    QCOMPARE(leg.value(QStringLiteral("departureAirport")).toString(), QStringLiteral("SNA"));
    QCOMPARE(leg.value(QStringLiteral("departureCity")).toString(), QStringLiteral("SNA"));
    QCOMPARE(leg.value(QStringLiteral("arrivalAirport")).toString(), QStringLiteral("JFK"));
    QCOMPARE(leg.value(QStringLiteral("arrivalCity")).toString(), QStringLiteral("JFK"));
    QCOMPARE(leg.value(QStringLiteral("seat")).toString(), QStringLiteral("14A"));
}

void TstTravelItemForm::aFlightWithLegsKeepsThem()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);
    QVariantMap first;
    first.insert(QStringLiteral("legIndex"), 1);
    first.insert(QStringLiteral("departureAirport"), QStringLiteral("SNA"));
    first.insert(QStringLiteral("arrivalAirport"), QStringLiteral("MSP"));
    QVariantMap second;
    second.insert(QStringLiteral("legIndex"), 2);
    second.insert(QStringLiteral("departureAirport"), QStringLiteral("MSP"));
    second.insert(QStringLiteral("arrivalAirport"), QStringLiteral("JFK"));
    vm.editor()->save(QStringLiteral("flight"), QStringLiteral("two1"), QStringLiteral("2026-09-23"),
                      QString(), QStringLiteral("kelby"), QStringLiteral("Delta"),
                      QStringLiteral("1422"), QString(), QString(), QString(), QString(),
                      QStringLiteral("CONF1"), QString(), QString(), QString(), QString(),
                      QVariantList{first, second});
    const QVariantList legs = vm.itemById(QStringLiteral("two1")).value(QStringLiteral("legs")).toList();
    QCOMPARE(legs.size(), 2);
    QCOMPARE(legs.at(1).toMap().value(QStringLiteral("arrivalAirport")).toString(),
             QStringLiteral("JFK"));
}

void TstTravelItemForm::aHotelSavesItsStayAndAddress()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);
    vm.editor()->save(QStringLiteral("hotel"), QStringLiteral("h1"), QStringLiteral("2026-09-23"),
                      QStringLiteral("2026-09-26"), QStringLiteral("jill"), QString(), QString(),
                      QString(), QString(), QString(), QString(), QStringLiteral("H-1"), QString(),
                      QStringLiteral("quiet room"), QStringLiteral("Harbor Inn"),
                      QStringLiteral("1 Pier"), QVariantList());
    const TravelItem item = store.findItem(QStringLiteral("h1"));
    QCOMPARE(item.itemType, QStringLiteral("hotel"));
    QCOMPARE(item.date, QStringLiteral("2026-09-23"));
    QCOMPARE(item.endDate, QStringLiteral("2026-09-26"));
    QCOMPARE(item.data().value(QStringLiteral("confirmation")).toString(), QStringLiteral("H-1"));
    QVERIFY(vm.shareText(QStringLiteral("h1")).contains(QStringLiteral("Harbor Inn")));
}

void TstTravelItemForm::aMissingTravelModelSavesNothing()
{
    TravelItemEditor editor(nullptr);
    editor.save(QStringLiteral("flight"), QStringLiteral("x"), QStringLiteral("2026-09-23"), QString(),
                QString(), QString(), QString(), QString(), QString(), QString(), QString(), QString(),
                QString(), QString(), QString(), QString(), QVariantList());
    editor.save(QStringLiteral("hotel"), QStringLiteral("y"), QStringLiteral("2026-09-23"), QString(),
                QString(), QString(), QString(), QString(), QString(), QString(), QString(), QString(),
                QString(), QString(), QString(), QString(), QVariantList());
    QVERIFY(true);
}

QTEST_MAIN(TstTravelItemForm)
#include "tst_travel_item_form.moc"
