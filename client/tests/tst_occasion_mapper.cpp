// Pure PocketBase occasion JSON -> Occasion. No I/O, no network.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QJsonArray>
#include <QJsonObject>

#include "OccasionMapper.h"

class TstOccasionMapper : public QObject
{
    Q_OBJECT

private slots:
    void k10PinTableMapsFieldsAndCritical();
    void visibleDayIdOverridesItemDay();
    void emptyLabelFallsBackToKind();
    void unpaddedStartYieldsEmptyTimeKeepsRaw();
    void twentyFourHundredYieldsEmptyTimeKeepsRaw();
    void brief05K13SortsStartThenEmptyLastThenLabelThenId();
    void overlapExcursionAndLunchBothKeptStartOrder();
    void emptyDraftsYieldEmptyVector();
    void seaDayRowsAreNotCritical();
    void liveBackAboardIsNotCritical();
    void eyebrowAndDetailCopiedVerbatim();
    void missingEyebrowAndDetailStayEmpty();
    void formatShipTimePins();
    void kindAndEndLandOnStruct();
    void shipTimeMinutesRejectsInvalid();
    void isCriticalReturnTrimsAndIgnoresKind();
    void mapOccasionItemsSkipsNonObjects();
    void sameStartSortsByLabelThenId();
};

namespace {

OccasionDraft draft(const QString &id, const QString &day, const QString &start,
                    const QString &label, const QString &kind,
                    const QString &dress = QString(),
                    const QString &end = QString(),
                    const QString &eyebrow = QString(),
                    const QString &detail = QString())
{
    OccasionDraft d;
    d.id = id;
    d.dayId = day;
    d.start = start;
    d.label = label;
    d.kind = kind;
    d.dressCode = dress;
    d.end = end;
    d.eyebrow = eyebrow;
    d.detail = detail;
    return d;
}

QJsonObject item(const QString &id, const QString &day, const QString &start,
                 const QString &label, const QString &kind,
                 const QString &dress = QString(),
                 const QString &end = QString())
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("day"), day);
    o.insert(QStringLiteral("start"), start);
    o.insert(QStringLiteral("label"), label);
    o.insert(QStringLiteral("kind"), kind);
    o.insert(QStringLiteral("dress_code"), dress);
    o.insert(QStringLiteral("end"), end);
    return o;
}

const Occasion *byId(const QVector<Occasion> &rows, const QString &id)
{
    for (const Occasion &row : rows) {
        if (row.id == id)
            return &row;
    }
    return nullptr;
}

} // namespace

void TstOccasionMapper::k10PinTableMapsFieldsAndCritical()
{
    QJsonArray items;
    items.append(item(QStringLiteral("o1"), QStringLiteral("day-h"),
                      QStringLiteral("08:00"), QStringLiteral("Ashore / tender"),
                      QStringLiteral("transit"), QStringLiteral("casual"),
                      QStringLiteral("09:00")));
    QJsonObject dinner = item(QStringLiteral("o2"), QStringLiteral("day-h"),
                              QStringLiteral("18:30"), QString(),
                              QStringLiteral("dinner"),
                              QStringLiteral("smart casual"),
                              QStringLiteral("21:00"));
    items.append(dinner);
    items.append(item(QStringLiteral("o3"), QStringLiteral("day-h"), QString(),
                      QStringLiteral("Pool / open deck"), QStringLiteral("pool"),
                      QStringLiteral("casual")));
    items.append(item(QStringLiteral("o4"), QStringLiteral("day-h"),
                      QStringLiteral("9:00"), QStringLiteral("Bad"),
                      QStringLiteral("other")));
    items.append(item(QStringLiteral("o5"), QStringLiteral("day-h"),
                      QStringLiteral("24:00"), QStringLiteral("Bad"),
                      QStringLiteral("other")));
    items.append(item(QStringLiteral("o6"), QStringLiteral("day-h"),
                      QStringLiteral("15:00"), QStringLiteral("Return to ship"),
                      QStringLiteral("transit"), QStringLiteral("casual"),
                      QStringLiteral("16:30")));

    const QVector<Occasion> rows =
        mapOccasionItems(items, QStringLiteral("day-h"));
    QCOMPARE(rows.size(), 6);

    const Occasion *o1 = byId(rows, QStringLiteral("o1"));
    QVERIFY(o1);
    QCOMPARE(o1->time, QStringLiteral("8:00 AM"));
    QCOMPARE(o1->clock, QStringLiteral("8:00"));
    QCOMPARE(o1->meridiem, QStringLiteral("am"));
    QCOMPARE(o1->name, QStringLiteral("Ashore / tender"));
    QCOMPARE(o1->note, QStringLiteral("casual"));
    QCOMPARE(o1->dayId, QStringLiteral("day-h"));
    QCOMPARE(o1->start, QStringLiteral("08:00"));
    QCOMPARE(o1->kind, QStringLiteral("transit"));
    QCOMPARE(o1->end, QStringLiteral("09:00"));
    QCOMPARE(o1->critical, false);
    QVERIFY(o1->artworkKey.isEmpty());

    const Occasion *o2 = byId(rows, QStringLiteral("o2"));
    QVERIFY(o2);
    QCOMPARE(o2->time, QStringLiteral("6:30 PM"));
    QCOMPARE(o2->name, QStringLiteral("dinner"));
    QCOMPARE(o2->note, QStringLiteral("smart casual"));
    QCOMPARE(o2->start, QStringLiteral("18:30"));
    QCOMPARE(o2->critical, false);

    const Occasion *o3 = byId(rows, QStringLiteral("o3"));
    QVERIFY(o3);
    QVERIFY(o3->time.isEmpty());
    QCOMPARE(o3->name, QStringLiteral("Pool / open deck"));
    QCOMPARE(o3->note, QStringLiteral("casual"));
    QVERIFY(o3->start.isEmpty());
    QCOMPARE(o3->critical, false);

    const Occasion *o4 = byId(rows, QStringLiteral("o4"));
    QVERIFY(o4);
    QVERIFY(o4->time.isEmpty());
    QCOMPARE(o4->name, QStringLiteral("Bad"));
    QVERIFY(o4->note.isEmpty());
    QCOMPARE(o4->start, QStringLiteral("9:00"));
    QCOMPARE(o4->critical, false);

    const Occasion *o5 = byId(rows, QStringLiteral("o5"));
    QVERIFY(o5);
    QVERIFY(o5->time.isEmpty());
    QCOMPARE(o5->start, QStringLiteral("24:00"));
    QCOMPARE(o5->critical, false);

    const Occasion *o6 = byId(rows, QStringLiteral("o6"));
    QVERIFY(o6);
    QCOMPARE(o6->time, QStringLiteral("3:00 PM"));
    QCOMPARE(o6->clock, QStringLiteral("3:00"));
    QCOMPARE(o6->meridiem, QStringLiteral("pm"));
    QCOMPARE(o6->name, QStringLiteral("Return to ship"));
    QCOMPARE(o6->note, QStringLiteral("casual"));
    QCOMPARE(o6->dayId, QStringLiteral("day-h"));
    QCOMPARE(o6->start, QStringLiteral("15:00"));
    QCOMPARE(o6->critical, true);
}

void TstOccasionMapper::visibleDayIdOverridesItemDay()
{
    QJsonArray items;
    items.append(item(QStringLiteral("o1"), QStringLiteral("day-old"),
                      QStringLiteral("08:00"), QStringLiteral("Ashore / tender"),
                      QStringLiteral("transit")));
    items.append(item(QStringLiteral("o2"), QStringLiteral("day-old"),
                      QStringLiteral("15:00"), QStringLiteral("Return to ship"),
                      QStringLiteral("transit")));
    const QVector<Occasion> rows =
        mapOccasionItems(items, QStringLiteral("day-h"));
    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows.at(0).dayId, QStringLiteral("day-h"));
    QCOMPARE(rows.at(1).dayId, QStringLiteral("day-h"));
}

void TstOccasionMapper::emptyLabelFallsBackToKind()
{
    const QVector<Occasion> rows = mapOccasions(
        {draft(QStringLiteral("o2"), QStringLiteral("day-h"),
               QStringLiteral("18:30"), QString(), QStringLiteral("dinner"),
               QStringLiteral("smart casual"))});
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.at(0).name, QStringLiteral("dinner"));
}

void TstOccasionMapper::unpaddedStartYieldsEmptyTimeKeepsRaw()
{
    const QVector<Occasion> rows = mapOccasions(
        {draft(QStringLiteral("o4"), QStringLiteral("day-h"),
               QStringLiteral("9:00"), QStringLiteral("Bad"),
               QStringLiteral("other"))});
    QCOMPARE(rows.size(), 1);
    QVERIFY(rows.at(0).time.isEmpty());
    QCOMPARE(rows.at(0).start, QStringLiteral("9:00"));
}

void TstOccasionMapper::twentyFourHundredYieldsEmptyTimeKeepsRaw()
{
    const QVector<Occasion> rows = mapOccasions(
        {draft(QStringLiteral("o5"), QStringLiteral("day-h"),
               QStringLiteral("24:00"), QStringLiteral("Bad"),
               QStringLiteral("other"))});
    QCOMPARE(rows.size(), 1);
    QVERIFY(rows.at(0).time.isEmpty());
    QCOMPARE(rows.at(0).start, QStringLiteral("24:00"));
}

void TstOccasionMapper::brief05K13SortsStartThenEmptyLastThenLabelThenId()
{
    const QVector<Occasion> rows = mapOccasions({
        draft(QStringLiteral("r"), QStringLiteral("day-h"),
              QStringLiteral("15:00"), QStringLiteral("Return to ship"),
              QStringLiteral("transit")),
        draft(QStringLiteral("z"), QStringLiteral("day-h"), QString(),
              QStringLiteral("Zeta"), QStringLiteral("other")),
        draft(QStringLiteral("e"), QStringLiteral("day-h"),
              QStringLiteral("09:00"), QStringLiteral("Port time / excursion"),
              QStringLiteral("excursion")),
    });
    QCOMPARE(rows.size(), 3);
    QCOMPARE(rows.at(0).name, QStringLiteral("Port time / excursion"));
    QCOMPARE(rows.at(1).name, QStringLiteral("Return to ship"));
    QCOMPARE(rows.at(2).name, QStringLiteral("Zeta"));
}

void TstOccasionMapper::overlapExcursionAndLunchBothKeptStartOrder()
{
    const QVector<Occasion> rows = mapOccasions({
        draft(QStringLiteral("lunch"), QStringLiteral("day-h"),
              QStringLiteral("13:00"), QStringLiteral("Lunch ashore"),
              QStringLiteral("lunch"), QStringLiteral("casual"),
              QStringLiteral("14:30")),
        draft(QStringLiteral("ex"), QStringLiteral("day-h"),
              QStringLiteral("09:00"), QStringLiteral("Port time / excursion"),
              QStringLiteral("excursion"), QStringLiteral("active / sportswear"),
              QStringLiteral("14:00")),
    });
    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows.at(0).id, QStringLiteral("ex"));
    QCOMPARE(rows.at(1).id, QStringLiteral("lunch"));
    QCOMPARE(rows.at(0).end, QStringLiteral("14:00"));
    QCOMPARE(rows.at(1).end, QStringLiteral("14:30"));
}

void TstOccasionMapper::emptyDraftsYieldEmptyVector()
{
    QCOMPARE(mapOccasions({}).size(), 0);
    QCOMPARE(mapOccasionItems(QJsonArray(), QString()).size(), 0);
}

void TstOccasionMapper::seaDayRowsAreNotCritical()
{
    const QVector<Occasion> rows = mapOccasions({
        draft(QStringLiteral("p"), QStringLiteral("day-s"),
              QStringLiteral("10:00"), QStringLiteral("Pool / open deck"),
              QStringLiteral("pool"), QStringLiteral("casual"),
              QStringLiteral("16:00")),
        draft(QStringLiteral("d"), QStringLiteral("day-s"),
              QStringLiteral("18:30"), QStringLiteral("Dinner onboard"),
              QStringLiteral("dinner"), QStringLiteral("smart casual"),
              QStringLiteral("21:00")),
        draft(QStringLiteral("s"), QStringLiteral("day-s"),
              QStringLiteral("20:00"), QStringLiteral("Show / theater"),
              QStringLiteral("show"), QStringLiteral("smart casual"),
              QStringLiteral("21:30")),
    });
    QCOMPARE(rows.size(), 3);
    for (const Occasion &row : rows)
        QCOMPARE(row.critical, false);
}

void TstOccasionMapper::liveBackAboardIsNotCritical()
{
    const QVector<Occasion> rows = mapOccasions(
        {draft(QStringLiteral("b"), QStringLiteral("day-h"),
               QStringLiteral("15:00"), QStringLiteral("Back aboard"),
               QStringLiteral("transit"))});
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.at(0).critical, false);
    QCOMPARE(rows.at(0).name, QStringLiteral("Back aboard"));
}

void TstOccasionMapper::eyebrowAndDetailCopiedVerbatim()
{
    OccasionDraft d =
        draft(QStringLiteral("o"), QStringLiteral("day-h"),
              QStringLiteral("08:00"), QStringLiteral("Ashore / tender"),
              QStringLiteral("transit"));
    d.eyebrow = QStringLiteral("DON'T MISS THE BOAT");
    d.detail = QStringLiteral("Garden Cafe is on deck 8.");
    const QVector<Occasion> rows = mapOccasions({d});
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.at(0).eyebrow, QStringLiteral("DON'T MISS THE BOAT"));
    QCOMPARE(rows.at(0).detail, QStringLiteral("Garden Cafe is on deck 8."));

    QJsonObject o = item(QStringLiteral("j"), QStringLiteral("day-h"),
                         QStringLiteral("08:00"),
                         QStringLiteral("Ashore / tender"),
                         QStringLiteral("transit"));
    o.insert(QStringLiteral("eyebrow"), QStringLiteral("DON'T MISS THE BOAT"));
    o.insert(QStringLiteral("detail"), QStringLiteral("Garden Cafe is on deck 8."));
    QJsonArray items;
    items.append(o);
    const QVector<Occasion> fromJson = mapOccasionItems(items, QString());
    QCOMPARE(fromJson.size(), 1);
    QCOMPARE(fromJson.at(0).eyebrow, QStringLiteral("DON'T MISS THE BOAT"));
    QCOMPARE(fromJson.at(0).detail, QStringLiteral("Garden Cafe is on deck 8."));
}

void TstOccasionMapper::missingEyebrowAndDetailStayEmpty()
{
    QJsonObject o = item(QStringLiteral("o"), QStringLiteral("day-h"),
                         QStringLiteral("08:00"),
                         QStringLiteral("Ashore / tender"),
                         QStringLiteral("transit"));
    QJsonArray items;
    items.append(o);
    const QVector<Occasion> rows = mapOccasionItems(items, QString());
    QCOMPARE(rows.size(), 1);
    QVERIFY(rows.at(0).eyebrow.isEmpty());
    QVERIFY(rows.at(0).detail.isEmpty());
    QCOMPARE(rows.at(0).dayId, QStringLiteral("day-h"));
}

void TstOccasionMapper::formatShipTimePins()
{
    QCOMPARE(formatShipTime(QStringLiteral("00:00")), QStringLiteral("12:00 AM"));
    QCOMPARE(formatShipTime(QStringLiteral("12:00")), QStringLiteral("12:00 PM"));
    QCOMPARE(formatShipTime(QStringLiteral("18:30")), QStringLiteral("6:30 PM"));
    QCOMPARE(formatShipTime(QStringLiteral("07:30")), QStringLiteral("7:30 AM"));
    QVERIFY(formatShipTime(QStringLiteral("9:00")).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("24:00")).isEmpty());
    QVERIFY(formatShipTime(QString()).isEmpty());
}

void TstOccasionMapper::kindAndEndLandOnStruct()
{
    const QVector<Occasion> rows = mapOccasions(
        {draft(QStringLiteral("o"), QStringLiteral("day-h"),
               QStringLiteral("08:00"), QStringLiteral("Ashore / tender"),
               QStringLiteral("transit"), QStringLiteral("casual"),
               QStringLiteral("09:00"))});
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.at(0).kind, QStringLiteral("transit"));
    QCOMPARE(rows.at(0).end, QStringLiteral("09:00"));
}

void TstOccasionMapper::shipTimeMinutesRejectsInvalid()
{
    QCOMPARE(shipTimeMinutes(QStringLiteral("00:00")), 0);
    QCOMPARE(shipTimeMinutes(QStringLiteral("23:59")), 23 * 60 + 59);
    QCOMPARE(shipTimeMinutes(QStringLiteral(" 08:00 ")), 8 * 60);
    QCOMPARE(shipTimeMinutes(QStringLiteral("9:00")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("24:00")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("23:60")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("ab:cd")), -1);
}

void TstOccasionMapper::isCriticalReturnTrimsAndIgnoresKind()
{
    QVERIFY(isCriticalReturn(QStringLiteral("transit"),
                             QStringLiteral("Return to ship")));
    QVERIFY(isCriticalReturn(QStringLiteral("dinner"),
                             QStringLiteral("  Return to ship  ")));
    QVERIFY(!isCriticalReturn(QStringLiteral("transit"),
                              QStringLiteral("Ashore / tender")));
    QVERIFY(!isCriticalReturn(QStringLiteral("dinner"), QString()));
    QVERIFY(!isCriticalReturn(QStringLiteral("transit"),
                              QStringLiteral("Back aboard")));
}

void TstOccasionMapper::mapOccasionItemsSkipsNonObjects()
{
    QJsonArray items;
    items.append(QStringLiteral("skip-me"));
    items.append(item(QStringLiteral("keep"), QStringLiteral("day-h"),
                      QStringLiteral("10:00"), QStringLiteral("Pool / open deck"),
                      QStringLiteral("pool")));
    items.append(QJsonValue());
    const QVector<Occasion> rows =
        mapOccasionItems(items, QStringLiteral("day-h"));
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.at(0).id, QStringLiteral("keep"));
}

void TstOccasionMapper::sameStartSortsByLabelThenId()
{
    const QVector<Occasion> rows = mapOccasions({
        draft(QStringLiteral("b"), QStringLiteral("day-h"),
              QStringLiteral("10:00"), QStringLiteral("Beta"),
              QStringLiteral("other")),
        draft(QStringLiteral("a2"), QStringLiteral("day-h"),
              QStringLiteral("10:00"), QStringLiteral("Alpha"),
              QStringLiteral("other")),
        draft(QStringLiteral("a1"), QStringLiteral("day-h"),
              QStringLiteral("10:00"), QStringLiteral("Alpha"),
              QStringLiteral("other")),
        draft(QStringLiteral("z1"), QStringLiteral("day-h"), QString(),
              QStringLiteral("Zed"), QStringLiteral("other")),
        draft(QStringLiteral("z0"), QStringLiteral("day-h"),
              QStringLiteral("24:00"), QStringLiteral("Zed"),
              QStringLiteral("other")),
    });
    QCOMPARE(rows.size(), 5);
    QCOMPARE(rows.at(0).id, QStringLiteral("a1"));
    QCOMPARE(rows.at(1).id, QStringLiteral("a2"));
    QCOMPARE(rows.at(2).id, QStringLiteral("b"));
    QCOMPARE(rows.at(3).id, QStringLiteral("z0"));
    QCOMPARE(rows.at(4).id, QStringLiteral("z1"));
}

QTEST_MAIN(TstOccasionMapper)
#include "tst_occasion_mapper.moc"
