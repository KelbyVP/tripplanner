// Brief 11 seam 1: the pure occasion mapper. No transport, no file, no clock.
// Every case calls OccasionMapper directly with server-shaped drafts or items.
//
// What this seam has to prove, beyond "the fields land in the right slots":
//   K10  no display field is a constant. `critical` is DERIVED, `eyebrow` and
//        `detail` are COPIED, and the mapper writes neither a `false` nor a
//        canned sentence of its own.
//   K11  Brief 05 K13 order, the same order timeline_lib.sortOccasions gives.
//   K12  the display time is formatted from `start`, and the raw `start` stays
//        on the row because the artwork subject key is built from it.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include "OccasionMapper.h"
#include "TripData.h"

using namespace OccasionMapper;

namespace {

const QString kDay = QStringLiteral("day-h");

/// One server row as the K10 pin table writes it.
OccasionDraft draft(const QString &id, const QString &start, const QString &label,
                    const QString &kind, const QString &dressCode)
{
    OccasionDraft d;
    d.id = id;
    d.dayId = kDay;
    d.kind = kind;
    d.label = label;
    d.start = start;
    d.dressCode = dressCode;
    return d;
}

/// The Brief 05 port template, in the arbitrary order a list reply may hold.
QVector<OccasionDraft> portTemplate()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o-dinner"), QStringLiteral("18:30"),
                      QStringLiteral("Dinner onboard"), QStringLiteral("dinner"),
                      QStringLiteral("smart casual")));
    rows.append(draft(QStringLiteral("o-return"), QStringLiteral("15:00"),
                      QStringLiteral("Return to ship"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("o-ashore"), QStringLiteral("08:00"),
                      QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("o-show"), QStringLiteral("20:30"),
                      QStringLiteral("Evening entertainment"), QStringLiteral("show"),
                      QStringLiteral("smart casual")));
    rows.append(draft(QStringLiteral("o-excursion"), QStringLiteral("09:00"),
                      QStringLiteral("Port time / excursion"), QStringLiteral("excursion"),
                      QStringLiteral("active / sportswear")));
    rows.append(draft(QStringLiteral("o-lunch"), QStringLiteral("13:00"),
                      QStringLiteral("Lunch ashore"), QStringLiteral("lunch"),
                      QStringLiteral("casual")));
    return rows;
}

/// The Brief 05 sea template: pool, dinner, show. No transit row anywhere.
QVector<OccasionDraft> seaTemplate()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("s-pool"), QStringLiteral("10:00"),
                      QStringLiteral("Pool / open deck"), QStringLiteral("pool"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("s-dinner"), QStringLiteral("18:30"),
                      QStringLiteral("Dinner onboard"), QStringLiteral("dinner"),
                      QStringLiteral("evening")));
    rows.append(draft(QStringLiteral("s-show"), QStringLiteral("20:30"),
                      QStringLiteral("Evening entertainment"), QStringLiteral("show"),
                      QStringLiteral("evening")));
    return rows;
}

QJsonObject item(const QString &id, const QString &day, const QString &start,
                 const QString &label, const QString &kind, const QString &dressCode)
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("day"), day);
    o.insert(QStringLiteral("start"), start);
    o.insert(QStringLiteral("label"), label);
    o.insert(QStringLiteral("kind"), kind);
    o.insert(QStringLiteral("dress_code"), dressCode);
    return o;
}

/// Names in painted order, so a sort case reads as one line.
QStringList namesOf(const QVector<Occasion> &rows)
{
    QStringList out;
    for (const Occasion &row : rows)
        out.append(row.name);
    return out;
}

} // namespace

class TstOccasionMapper : public QObject
{
    Q_OBJECT

private slots:
    // K12 - the display time
    void formatsShipTimeAcrossTheDay();
    void formatsNothingFromAnUnusableStart();
    void shipTimeMinutesAcceptsOnlyPaddedHhMm();

    // K10 - the field map
    void portTemplateMapsEveryRole();
    void pinTableRowsMapExactly();
    void emptyLabelFallsBackToKind();
    void visibleDayIdWinsOverTheItemDay();
    void itemDayIsKeptWhenNoVisibleDayIsGiven();
    void unpaddedStartYieldsNoTimeAndKeepsTheRawValue();
    void hourTwentyFourYieldsNoTimeAndKeepsTheRawValue();
    void eyebrowAndDetailAreCopiedVerbatim();
    void absentEyebrowAndDetailStayEmpty();
    void liveRowsCarryNoArtworkKey();

    // K10 - critical is derived, never written
    void returnToShipRowIsCriticalOnAPortDay();
    void allAboardStartMakesARowCritical();
    void allAboardMatchesOnUnpaddedTextToo();
    void emptyAllAboardMarksNothingCritical();
    void seaDayHasNoCriticalRow();

    // K11 / Brief 05 K13 - the order
    void sortsByStartThenEmptyThenLabelThenId();
    void overlappingRowsAreBothKeptInStartOrder();
    void emptyDraftsMapToAnEmptyList();

    // mapOccasionItems
    void itemsMapThroughTheSameRules();
    void nonObjectItemsAreSkipped();
    void missingItemKeysMapToEmptyStrings();
};

void TstOccasionMapper::formatsShipTimeAcrossTheDay()
{
    QCOMPARE(formatShipTime(QStringLiteral("07:30")), QStringLiteral("7:30 AM"));
    QCOMPARE(formatShipTime(QStringLiteral("18:30")), QStringLiteral("6:30 PM"));
    QCOMPARE(formatShipTime(QStringLiteral("00:00")), QStringLiteral("12:00 AM"));
    QCOMPARE(formatShipTime(QStringLiteral("12:00")), QStringLiteral("12:00 PM"));
    QCOMPARE(formatShipTime(QStringLiteral("00:05")), QStringLiteral("12:05 AM"));
    QCOMPARE(formatShipTime(QStringLiteral("23:59")), QStringLiteral("11:59 PM"));
    QCOMPARE(formatShipTime(QStringLiteral("13:00")), QStringLiteral("1:00 PM"));
}

void TstOccasionMapper::formatsNothingFromAnUnusableStart()
{
    QVERIFY(formatShipTime(QString()).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("")).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("9:00")).isEmpty());   // Brief 05 K12
    QVERIFY(formatShipTime(QStringLiteral("24:00")).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("08:60")).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("noon")).isEmpty());
    QVERIFY(formatShipTime(QStringLiteral("08:00:00")).isEmpty());
}

void TstOccasionMapper::shipTimeMinutesAcceptsOnlyPaddedHhMm()
{
    QCOMPARE(shipTimeMinutes(QStringLiteral("00:00")), 0);
    QCOMPARE(shipTimeMinutes(QStringLiteral("08:00")), 480);
    QCOMPARE(shipTimeMinutes(QStringLiteral("23:59")), 1439);
    QCOMPARE(shipTimeMinutes(QStringLiteral(" 15:00 ")), 900); // trimmed, then parsed
    QCOMPARE(shipTimeMinutes(QStringLiteral("9:00")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("24:00")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("08:60")), -1);
    QCOMPARE(shipTimeMinutes(QString()), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("aa:bb")), -1);
    QCOMPARE(shipTimeMinutes(QStringLiteral("08-00")), -1); // right length, wrong shape
}

void TstOccasionMapper::portTemplateMapsEveryRole()
{
    const QVector<Occasion> rows = mapOccasions(portTemplate());
    QCOMPARE(rows.size(), 6);
    QCOMPARE(namesOf(rows),
             (QStringList{QStringLiteral("Ashore / tender"), QStringLiteral("Port time / excursion"),
                          QStringLiteral("Lunch ashore"), QStringLiteral("Return to ship"),
                          QStringLiteral("Dinner onboard"),
                          QStringLiteral("Evening entertainment")}));

    const Occasion &first = rows.at(0);
    QCOMPARE(first.id, QStringLiteral("o-ashore"));
    QCOMPARE(first.dayId, kDay);
    QCOMPARE(first.start, QStringLiteral("08:00")); // raw, for the artwork key
    QCOMPARE(first.time, QStringLiteral("8:00 AM"));
    QCOMPARE(first.clock, QStringLiteral("8:00"));
    QCOMPARE(first.meridiem, QStringLiteral("am"));
    QCOMPARE(first.note, QStringLiteral("casual")); // note IS dress_code (K10)
    QCOMPARE(first.kind, QStringLiteral("transit"));

    const Occasion &dinner = rows.at(4);
    QCOMPARE(dinner.time, QStringLiteral("6:30 PM"));
    QCOMPARE(dinner.meridiem, QStringLiteral("pm"));
    QCOMPARE(dinner.note, QStringLiteral("smart casual"));
}

void TstOccasionMapper::pinTableRowsMapExactly()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o1"), QStringLiteral("08:00"),
                      QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("o2"), QStringLiteral("18:30"), QString(),
                      QStringLiteral("dinner"), QStringLiteral("smart casual")));
    rows.append(draft(QStringLiteral("o3"), QString(), QStringLiteral("Pool / open deck"),
                      QStringLiteral("pool"), QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("o4"), QStringLiteral("9:00"), QStringLiteral("Bad"),
                      QStringLiteral("other"), QString()));
    rows.append(draft(QStringLiteral("o5"), QStringLiteral("24:00"), QStringLiteral("Bad"),
                      QStringLiteral("other"), QString()));

    const QVector<Occasion> mapped = mapOccasions(rows);
    QCOMPARE(mapped.size(), 5);

    QHash<QString, Occasion> byId;
    for (const Occasion &row : mapped)
        byId.insert(row.id, row);

    QCOMPARE(byId.value(QStringLiteral("o1")).time, QStringLiteral("8:00 AM"));
    QCOMPARE(byId.value(QStringLiteral("o1")).name, QStringLiteral("Ashore / tender"));
    QCOMPARE(byId.value(QStringLiteral("o1")).note, QStringLiteral("casual"));
    QCOMPARE(byId.value(QStringLiteral("o1")).start, QStringLiteral("08:00"));

    QCOMPARE(byId.value(QStringLiteral("o2")).time, QStringLiteral("6:30 PM"));
    QCOMPARE(byId.value(QStringLiteral("o2")).name, QStringLiteral("dinner"));
    QCOMPARE(byId.value(QStringLiteral("o2")).note, QStringLiteral("smart casual"));

    QVERIFY(byId.value(QStringLiteral("o3")).time.isEmpty());
    QCOMPARE(byId.value(QStringLiteral("o3")).name, QStringLiteral("Pool / open deck"));
    QVERIFY(byId.value(QStringLiteral("o3")).start.isEmpty());

    QVERIFY(byId.value(QStringLiteral("o4")).time.isEmpty());
    QCOMPARE(byId.value(QStringLiteral("o4")).start, QStringLiteral("9:00"));
    QVERIFY(byId.value(QStringLiteral("o4")).note.isEmpty());

    QVERIFY(byId.value(QStringLiteral("o5")).time.isEmpty());
    QCOMPARE(byId.value(QStringLiteral("o5")).start, QStringLiteral("24:00"));

    for (const Occasion &row : mapped)
        QCOMPARE(row.dayId, kDay);
}

void TstOccasionMapper::emptyLabelFallsBackToKind()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o2"), QStringLiteral("18:30"), QStringLiteral("   "),
                      QStringLiteral("dinner"), QStringLiteral("smart casual")));
    const QVector<Occasion> mapped = mapOccasions(rows);
    QCOMPARE(mapped.size(), 1);
    QCOMPARE(mapped.at(0).name, QStringLiteral("dinner"));
}

void TstOccasionMapper::visibleDayIdWinsOverTheItemDay()
{
    QJsonArray items;
    items.append(item(QStringLiteral("o1"), QStringLiteral("day-old"), QStringLiteral("08:00"),
                      QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    items.append(item(QStringLiteral("o2"), QStringLiteral("day-old"), QStringLiteral("18:30"),
                      QStringLiteral("Dinner onboard"), QStringLiteral("dinner"),
                      QStringLiteral("smart casual")));
    const QVector<Occasion> mapped = mapOccasionItems(items, kDay);
    QCOMPARE(mapped.size(), 2);
    for (const Occasion &row : mapped)
        QCOMPARE(row.dayId, kDay);
}

void TstOccasionMapper::itemDayIsKeptWhenNoVisibleDayIsGiven()
{
    QJsonArray items;
    items.append(item(QStringLiteral("o1"), QStringLiteral("day-old"), QStringLiteral("08:00"),
                      QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    const QVector<Occasion> mapped = mapOccasionItems(items, QString());
    QCOMPARE(mapped.size(), 1);
    QCOMPARE(mapped.at(0).dayId, QStringLiteral("day-old"));
}

void TstOccasionMapper::unpaddedStartYieldsNoTimeAndKeepsTheRawValue()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o4"), QStringLiteral("9:00"), QStringLiteral("Bad"),
                      QStringLiteral("other"), QString()));
    const Occasion row = mapOccasions(rows).at(0);
    QVERIFY(row.time.isEmpty());
    QVERIFY(row.clock.isEmpty());
    QVERIFY(row.meridiem.isEmpty());
    QCOMPARE(row.start, QStringLiteral("9:00"));
}

void TstOccasionMapper::hourTwentyFourYieldsNoTimeAndKeepsTheRawValue()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o5"), QStringLiteral("24:00"), QStringLiteral("Bad"),
                      QStringLiteral("other"), QString()));
    const Occasion row = mapOccasions(rows).at(0);
    QVERIFY(row.time.isEmpty());
    QCOMPARE(row.start, QStringLiteral("24:00"));
}

void TstOccasionMapper::eyebrowAndDetailAreCopiedVerbatim()
{
    // K9 columns, K10 rule: copied, never composed and never replaced.
    OccasionDraft d = draft(QStringLiteral("o-return"), QStringLiteral("15:00"),
                            QStringLiteral("Return to ship"), QStringLiteral("transit"),
                            QStringLiteral("casual"));
    d.eyebrow = QStringLiteral("DON'T MISS THE BOAT");
    d.detail = QStringLiteral("Be back at the pier before all aboard.");
    const Occasion row = mapOccasions({d}).at(0);
    QCOMPARE(row.eyebrow, QStringLiteral("DON'T MISS THE BOAT"));
    QCOMPARE(row.detail, QStringLiteral("Be back at the pier before all aboard."));
}

void TstOccasionMapper::absentEyebrowAndDetailStayEmpty()
{
    // The sheet then falls back to note (dress_code). No canned sentence here.
    const QVector<Occasion> rows = mapOccasions(portTemplate());
    for (const Occasion &row : rows) {
        QVERIFY2(row.eyebrow.isEmpty(), qPrintable(row.name));
        QVERIFY2(row.detail.isEmpty(), qPrintable(row.name));
    }
}

void TstOccasionMapper::liveRowsCarryNoArtworkKey()
{
    // Stage 4 keys a live row from id / dayId / start / name, never a fixture key.
    for (const Occasion &row : mapOccasions(portTemplate()))
        QVERIFY(row.artworkKey.isEmpty());
}

void TstOccasionMapper::returnToShipRowIsCriticalOnAPortDay()
{
    const QVector<Occasion> rows = mapOccasions(portTemplate());
    QHash<QString, Occasion> byId;
    for (const Occasion &row : rows)
        byId.insert(row.id, row);
    // The red row survives the live swap: it is derived from kind, not written.
    QVERIFY(byId.value(QStringLiteral("o-return")).critical);
    // Brief 05 gives the ashore transit row the same kind, so it is red too.
    QVERIFY(byId.value(QStringLiteral("o-ashore")).critical);
    // Everything else on the day stays quiet.
    QVERIFY(!byId.value(QStringLiteral("o-excursion")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-lunch")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-dinner")).critical);
    QVERIFY(!byId.value(QStringLiteral("o-show")).critical);
}

void TstOccasionMapper::allAboardStartMakesARowCritical()
{
    OccasionDraft d = draft(QStringLiteral("o-lunch"), QStringLiteral("16:30"),
                            QStringLiteral("Lunch ashore"), QStringLiteral("lunch"),
                            QStringLiteral("casual"));
    d.allAboard = QStringLiteral("16:30");
    const Occasion row = mapOccasions({d}).at(0);
    QVERIFY(row.critical);

    d.allAboard = QStringLiteral("17:00");
    QVERIFY(!mapOccasions({d}).at(0).critical);
}

void TstOccasionMapper::allAboardMatchesOnUnpaddedTextToo()
{
    // Neither side parses, so the comparison is the raw text. A curator who
    // typed "9:00" on both must still get the red row.
    OccasionDraft d = draft(QStringLiteral("o-lunch"), QStringLiteral("9:00"),
                            QStringLiteral("Lunch ashore"), QStringLiteral("lunch"),
                            QStringLiteral("casual"));
    d.allAboard = QStringLiteral(" 9:00 ");
    QVERIFY(mapOccasions({d}).at(0).critical);

    d.allAboard = QStringLiteral("9:30");
    QVERIFY(!mapOccasions({d}).at(0).critical);
}

void TstOccasionMapper::emptyAllAboardMarksNothingCritical()
{
    OccasionDraft d = draft(QStringLiteral("o-lunch"), QString(), QStringLiteral("Lunch ashore"),
                            QStringLiteral("lunch"), QStringLiteral("casual"));
    d.allAboard = QString();
    QVERIFY(!mapOccasions({d}).at(0).critical);
    d.allAboard = QStringLiteral("   ");
    QVERIFY(!mapOccasions({d}).at(0).critical);
}

void TstOccasionMapper::seaDayHasNoCriticalRow()
{
    for (const Occasion &row : mapOccasions(seaTemplate()))
        QVERIFY2(!row.critical, qPrintable(row.name));
}

void TstOccasionMapper::sortsByStartThenEmptyThenLabelThenId()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("z1"), QStringLiteral("15:00"),
                      QStringLiteral("Return to ship"), QStringLiteral("transit"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("z2"), QString(), QStringLiteral("Zeta"),
                      QStringLiteral("other"), QString()));
    rows.append(draft(QStringLiteral("z3"), QStringLiteral("09:00"),
                      QStringLiteral("Port time / excursion"), QStringLiteral("excursion"),
                      QStringLiteral("active / sportswear")));
    QCOMPARE(namesOf(mapOccasions(rows)),
             (QStringList{QStringLiteral("Port time / excursion"),
                          QStringLiteral("Return to ship"), QStringLiteral("Zeta")}));

    // Two empty starts order by label, then by id.
    QVector<OccasionDraft> ties;
    ties.append(draft(QStringLiteral("b"), QString(), QStringLiteral("Zeta"),
                      QStringLiteral("other"), QString()));
    ties.append(draft(QStringLiteral("a"), QString(), QStringLiteral("Zeta"),
                      QStringLiteral("other"), QString()));
    ties.append(draft(QStringLiteral("c"), QString(), QStringLiteral("Alpha"),
                      QStringLiteral("other"), QString()));
    const QVector<Occasion> tied = mapOccasions(ties);
    QCOMPARE(tied.at(0).id, QStringLiteral("c"));
    QCOMPARE(tied.at(1).id, QStringLiteral("a"));
    QCOMPARE(tied.at(2).id, QStringLiteral("b"));

    // Two rows on the same minute order by label, then by id.
    QVector<OccasionDraft> sameMinute;
    sameMinute.append(draft(QStringLiteral("m2"), QStringLiteral("09:00"),
                            QStringLiteral("Beta"), QStringLiteral("other"), QString()));
    sameMinute.append(draft(QStringLiteral("m1"), QStringLiteral("09:00"),
                            QStringLiteral("Beta"), QStringLiteral("other"), QString()));
    sameMinute.append(draft(QStringLiteral("m3"), QStringLiteral("09:00"),
                            QStringLiteral("Alpha"), QStringLiteral("other"), QString()));
    const QVector<Occasion> minute = mapOccasions(sameMinute);
    QCOMPARE(minute.at(0).id, QStringLiteral("m3"));
    QCOMPARE(minute.at(1).id, QStringLiteral("m1"));
    QCOMPARE(minute.at(2).id, QStringLiteral("m2"));
}

void TstOccasionMapper::overlappingRowsAreBothKeptInStartOrder()
{
    QVector<OccasionDraft> rows;
    rows.append(draft(QStringLiteral("o-lunch"), QStringLiteral("13:00"),
                      QStringLiteral("Lunch ashore"), QStringLiteral("lunch"),
                      QStringLiteral("casual")));
    rows.append(draft(QStringLiteral("o-excursion"), QStringLiteral("09:00"),
                      QStringLiteral("Port time / excursion"), QStringLiteral("excursion"),
                      QStringLiteral("active / sportswear")));
    rows[0].end = QStringLiteral("14:30");
    rows[1].end = QStringLiteral("14:00"); // the two windows overlap
    const QVector<Occasion> mapped = mapOccasions(rows);
    QCOMPARE(mapped.size(), 2);
    QCOMPARE(mapped.at(0).name, QStringLiteral("Port time / excursion"));
    QCOMPARE(mapped.at(0).end, QStringLiteral("14:00")); // carried, never painted
    QCOMPARE(mapped.at(1).name, QStringLiteral("Lunch ashore"));
    QCOMPARE(mapped.at(1).end, QStringLiteral("14:30"));
}

void TstOccasionMapper::emptyDraftsMapToAnEmptyList()
{
    QVERIFY(mapOccasions({}).isEmpty());
    QVERIFY(mapOccasionItems(QJsonArray(), kDay).isEmpty());
}

void TstOccasionMapper::itemsMapThroughTheSameRules()
{
    QJsonArray items;
    QJsonObject ret = item(QStringLiteral("o-return"), QStringLiteral("day-old"),
                           QStringLiteral("15:00"), QStringLiteral("Return to ship"),
                           QStringLiteral("transit"), QStringLiteral("casual"));
    ret.insert(QStringLiteral("end"), QStringLiteral("16:30"));
    ret.insert(QStringLiteral("eyebrow"), QStringLiteral("BACK ABOARD"));
    ret.insert(QStringLiteral("detail"), QStringLiteral("The gangway closes early today."));
    items.append(ret);
    items.append(item(QStringLiteral("o-excursion"), QStringLiteral("day-old"),
                      QStringLiteral("09:00"), QStringLiteral("Port time / excursion"),
                      QStringLiteral("excursion"), QStringLiteral("active / sportswear")));

    const QVector<Occasion> mapped = mapOccasionItems(items, kDay);
    QCOMPARE(mapped.size(), 2);
    QCOMPARE(mapped.at(0).name, QStringLiteral("Port time / excursion"));

    const Occasion &row = mapped.at(1);
    QCOMPARE(row.id, QStringLiteral("o-return"));
    QCOMPARE(row.dayId, kDay);
    QCOMPARE(row.time, QStringLiteral("3:00 PM"));
    QCOMPARE(row.start, QStringLiteral("15:00"));
    QCOMPARE(row.end, QStringLiteral("16:30"));
    QCOMPARE(row.kind, QStringLiteral("transit"));
    QCOMPARE(row.note, QStringLiteral("casual"));
    QCOMPARE(row.eyebrow, QStringLiteral("BACK ABOARD"));
    QCOMPARE(row.detail, QStringLiteral("The gangway closes early today."));
    QVERIFY(row.critical);
}

void TstOccasionMapper::nonObjectItemsAreSkipped()
{
    QJsonArray items;
    items.append(QJsonValue(QStringLiteral("o-return")));
    items.append(QJsonValue(7));
    items.append(QJsonValue::Null);
    items.append(item(QStringLiteral("o-lunch"), QStringLiteral("day-old"),
                      QStringLiteral("13:00"), QStringLiteral("Lunch ashore"),
                      QStringLiteral("lunch"), QStringLiteral("casual")));
    const QVector<Occasion> mapped = mapOccasionItems(items, kDay);
    QCOMPARE(mapped.size(), 1);
    QCOMPARE(mapped.at(0).id, QStringLiteral("o-lunch"));
}

void TstOccasionMapper::missingItemKeysMapToEmptyStrings()
{
    QJsonArray items;
    QJsonObject bare;
    bare.insert(QStringLiteral("id"), QStringLiteral("o-bare"));
    items.append(bare);
    const QVector<Occasion> mapped = mapOccasionItems(items, kDay);
    QCOMPARE(mapped.size(), 1);
    const Occasion &row = mapped.at(0);
    QCOMPARE(row.id, QStringLiteral("o-bare"));
    QCOMPARE(row.dayId, kDay);
    QVERIFY(row.name.isEmpty()); // no label and no kind is an empty title, not copy
    QVERIFY(row.time.isEmpty());
    QVERIFY(row.start.isEmpty());
    QVERIFY(row.end.isEmpty());
    QVERIFY(row.note.isEmpty());
    QVERIFY(row.eyebrow.isEmpty());
    QVERIFY(row.detail.isEmpty());
    QVERIFY(!row.critical);
}

QTEST_MAIN(TstOccasionMapper)
#include "tst_occasion_mapper.moc"
