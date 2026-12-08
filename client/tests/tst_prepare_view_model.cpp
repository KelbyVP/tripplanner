#include "TpNoModalDialogs.h"
#include "SessionInstall.h"

#include <QtTest>
#include <QDate>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "prepare/PrepareViewModel.h"
#include "fake/FakeTripRepository.h"
#include "support/EscapeDays.h"

namespace {
QVector<DayRow> escapeDays()
{
    return tptest::escapeDays();
}

DayRow day(const QDate &date, const QString &kind, const QString &portName,
           const QString &country)
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    return row;
}

} // namespace

class TstPrepareViewModel : public QObject
{
    Q_OBJECT

private slots:
    void emptyTripHasNoRequirements();
    void escapeItineraryExtractsFourCountries();
    void passportExpiryFailsSixMonthRule();
    void passportExpiryPassesSixMonthRule();
    void testNonUsNationalityAndOtherCountries();
    void testModelEdgeCasesAndNullRepo();
    void thePortListAnswersOnlyForARealRowAndKnownRole();
    void theWhyLineNamesBothBagsAgainstTheirLimits();
    void aWindyDryPortShowsTheWindBadge();
    void testEmptyLineAndSingletonAccess();
    void usCitizenCanadaExempt();
    void portugalSpainSchengenDetails();
    void createSingletonAccess();
    void repositorySwapClearsRequirements();
    void chipsAreComposedByTheViewModel();
    void portCallsListedInItineraryOrderOnceEach();
    void portModelEmptyWithoutRepositoryOrTrip();
    void goldenVectorsMatchThePack();
    void luggageAndClimateLines();
    void persistedProfileLoadsAndLandDestinationsPopulateClimateRail();
};

namespace {
bool g_prepareAttached = false;
void markPrepareAttached(QObject *object)
{
    g_prepareAttached = qobject_cast<PrepareViewModel *>(object) != nullptr;
}
}

void TstPrepareViewModel::emptyTripHasNoRequirements()
{
    FakeTripRepository fake;
    PrepareViewModel prepare(&fake);
    QCOMPARE(prepare.requirementModel()->rowCount(), 0);
}

void TstPrepareViewModel::escapeItineraryExtractsFourCountries()
{
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    PrepareViewModel prepare(&fake);
    
    auto model = prepare.requirementModel();
    // 1 passport req + 4 countries (Canada, Portugal, UK territory, Spain) = 5
    QCOMPARE(model->rowCount(), 5);

    bool foundCanada = false;
    bool foundPortugal = false;
    bool foundGibraltar = false;
    bool foundSpain = false;

    for (int i = 0; i < model->rowCount(); ++i) {
        QString c = model->data(model->index(i, 0), RequirementListModel::CountryRole).toString();
        if (c == "Canada") foundCanada = true;
        if (c == "Portugal") foundPortugal = true;
        if (c == "UK territory") foundGibraltar = true;
        if (c == "Spain") foundSpain = true;
    }

    QVERIFY(foundCanada);
    QVERIFY(foundPortugal);
    QVERIFY(foundGibraltar);
    QVERIFY(foundSpain);
}

void TstPrepareViewModel::passportExpiryFailsSixMonthRule()
{
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    PrepareViewModel prepare(&fake);
    // Escape ends on 2026-10-12
    // 6 months later is 2027-04-12
    prepare.setPassportExpiry(QDate(2027, 4, 11)); // One day short
    
    auto model = prepare.requirementModel();
    QString status = model->data(model->index(0, 0), RequirementListModel::StatusRole).toString();
    QCOMPARE(status, QStringLiteral("action_needed"));
}

void TstPrepareViewModel::passportExpiryPassesSixMonthRule()
{
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    PrepareViewModel prepare(&fake);
    // Escape ends on 2026-10-12
    // 6 months later is 2027-04-12
    prepare.setPassportExpiry(QDate(2027, 4, 12)); // Exact
    
    auto model = prepare.requirementModel();
    QString status = model->data(model->index(0, 0), RequirementListModel::StatusRole).toString();
    QCOMPARE(status, QStringLiteral("valid"));
}

void TstPrepareViewModel::testNonUsNationalityAndOtherCountries()
{
    FakeTripRepository fake;
    QVector<DayRow> days = {
        day(QDate(2026, 5, 1), "port", "St. George", "Bermuda"),
        day(QDate(2026, 5, 3), "port", "Halifax", "Canada"),
        day(QDate(2026, 5, 5), "port", "Gibraltar", "Gibraltar")
    };
    fake.setDayRows(days);

    PrepareViewModel prepare(&fake);
    prepare.setNationality("FR"); // Non-US
    prepare.refresh();

    auto model = prepare.requirementModel();
    // 1 passport + 3 countries = 4
    QCOMPARE(model->rowCount(), 4);

    bool checkedCanadaEta = false;
    bool checkedBermudaOther = false;
    bool checkedGibraltar = false;

    for (int i = 0; i < model->rowCount(); ++i) {
        QString details = model->data(model->index(i, 0), RequirementListModel::DetailsRole).toString();
        if (details.contains("Check Canada entry documents (eTA)")) checkedCanadaEta = true;
        if (details.contains("Verify entry requirements.")) checkedBermudaOther = true;
        if (details.contains("Gibraltar entry rules")) checkedGibraltar = true;
    }

    QVERIFY(checkedCanadaEta);
    QVERIFY(checkedBermudaOther);
    QVERIFY(checkedGibraltar);
}

void TstPrepareViewModel::testModelEdgeCasesAndNullRepo()
{
    PrepareViewModel prepareNull(static_cast<ITripRepository *>(nullptr));
    prepareNull.refresh();
    prepareNull.setPassportExpiry(QDate(2027, 1, 1));
    prepareNull.setNationality("CA");
    QCOMPARE(prepareNull.requirementModel()->rowCount(), 0);

    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    PrepareViewModel prepare(&fake);
    auto model = prepare.requirementModel();

    // rowCount with parent
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);

    // data with invalid index or out of bounds
    QCOMPARE(model->data(QModelIndex(), RequirementListModel::CountryRole), QVariant());
    QCOMPARE(model->data(model->index(999, 0), RequirementListModel::CountryRole), QVariant());

    // data with all roles
    QModelIndex idx = model->index(0, 0);
    QVERIFY(model->data(idx, RequirementListModel::CountryRole).isValid());
    QVERIFY(model->data(idx, RequirementListModel::RequirementTypeRole).isValid());
    QVERIFY(model->data(idx, RequirementListModel::StatusRole).isValid());
    QVERIFY(model->data(idx, RequirementListModel::DeadlineDateRole).isValid());
    QVERIFY(model->data(idx, RequirementListModel::DetailsRole).isValid());
    QCOMPARE(model->data(idx, 9999), QVariant());

    // roleNames
    auto roles = model->roleNames();
    QCOMPARE(roles.value(RequirementListModel::CountryRole), QByteArray("country"));
    QCOMPARE(roles.value(RequirementListModel::DetailsRole), QByteArray("details"));
}

void TstPrepareViewModel::testEmptyLineAndSingletonAccess()
{
    PrepareViewModel prepareDefault(static_cast<QObject *>(nullptr));
    QCOMPARE(prepareDefault.emptyLine(), QStringLiteral("No entry requirements pending"));
    QVERIFY(prepareDefault.tripRepository() == nullptr);
    QVERIFY(prepareDefault.isEmpty());

    QSignalSpy spy(&prepareDefault, &PrepareViewModel::requirementsChanged);
    FakeTripRepository fake;
    prepareDefault.setTripRepository(&fake);
    QCOMPARE(prepareDefault.tripRepository(), &fake);
    QVERIFY(prepareDefault.isEmpty());

    fake.setDayRows(escapeDays());
    prepareDefault.refresh();
    QVERIFY(!prepareDefault.isEmpty());
    QVERIFY(spy.count() > 0);
}

void TstPrepareViewModel::usCitizenCanadaExempt()
{
    FakeTripRepository fake;
    fake.setDayRows({
        day(QDate(2026, 5, 3), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
    });
    PrepareViewModel prepare(&fake);
    prepare.setNationality(QStringLiteral("US"));
    prepare.refresh();

    auto model = prepare.requirementModel();
    bool foundExempt = false;
    for (int i = 0; i < model->rowCount(); ++i) {
        const QString details = model->data(model->index(i, 0), RequirementListModel::DetailsRole).toString();
        if (details.contains(QStringLiteral("exempt from Canada eTA"))) {
            foundExempt = true;
            QCOMPARE(model->data(model->index(i, 0), RequirementListModel::StatusRole).toString(),
                     QStringLiteral("exempt"));
        }
    }
    QVERIFY(foundExempt);
}

void TstPrepareViewModel::portugalSpainSchengenDetails()
{
    FakeTripRepository fake;
    fake.setDayRows({
        day(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")),
        day(QDate(2026, 10, 8), QStringLiteral("port"), QStringLiteral("Motril"), QStringLiteral("Spain")),
    });
    PrepareViewModel prepare(&fake);
    prepare.refresh();

    auto model = prepare.requirementModel();
    int schengenRows = 0;
    for (int i = 0; i < model->rowCount(); ++i) {
        const QString details = model->data(model->index(i, 0), RequirementListModel::DetailsRole).toString();
        if (details.contains(QStringLiteral("Schengen"))) {
            ++schengenRows;
        }
    }
    QCOMPARE(schengenRows, 2);
}

void TstPrepareViewModel::repositorySwapClearsRequirements()
{
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    PrepareViewModel prepare(&fake);
    QVERIFY(prepare.requirementModel()->rowCount() > 0);
    prepare.setTripRepository(&fake);
    prepare.setTripRepository(nullptr);
    QCOMPARE(prepare.requirementModel()->rowCount(), 0);
}

void TstPrepareViewModel::createSingletonAccess()
{
    SessionInstall::arm(&markPrepareAttached);
    PrepareViewModel *a = PrepareViewModel::create(nullptr, nullptr);
    QVERIFY(g_prepareAttached);
    PrepareViewModel *b = PrepareViewModel::create(nullptr, nullptr);
    QCOMPARE(a, b);
    QCOMPARE(a->emptyLine(), QStringLiteral("No entry requirements pending"));
}

void TstPrepareViewModel::chipsAreComposedByTheViewModel()
{
    // Brief 22 K4/K9. The chip is the 2-word at-rest condition, composed by
    // C++ the way Pack composes its lines, so QML paints and never maps.
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    PrepareViewModel prepare(&fake);
    prepare.setNationality("US");

    auto model = prepare.requirementModel();
    QCOMPARE(model->roleNames().value(RequirementListModel::ChipRole),
             QByteArray("chip"));

    bool sawPassportChip = false;
    bool sawCanadaChip = false;
    bool sawSchengenChip = false;
    bool sawGibraltarChip = false;
    for (int i = 0; i < model->rowCount(); ++i) {
        const QString country = model->data(model->index(i, 0),
            RequirementListModel::CountryRole).toString();
        const QString chip = model->data(model->index(i, 0),
            RequirementListModel::ChipRole).toString();
        if (model->data(model->index(i, 0), RequirementListModel::RequirementTypeRole)
                .toString() == QStringLiteral("Passport")) {
            QCOMPARE(chip, QStringLiteral("6-month rule"));
            sawPassportChip = true;
        }
        if (country == QStringLiteral("Canada")) {
            QCOMPARE(chip, QStringLiteral("eTA exempt"));
            sawCanadaChip = true;
        }
        if (country == QStringLiteral("Portugal") || country == QStringLiteral("Spain")) {
            QCOMPARE(chip, QStringLiteral("90/180 rule"));
            sawSchengenChip = true;
        }
        if (country == QStringLiteral("UK territory")) {
            QCOMPARE(chip, QStringLiteral("UK border"));
            sawGibraltarChip = true;
        }
    }
    QVERIFY(sawPassportChip);
    QVERIFY(sawCanadaChip);
    QVERIFY(sawSchengenChip);
    QVERIFY(sawGibraltarChip);
}

void TstPrepareViewModel::portCallsListedInItineraryOrderOnceEach()
{
    // Brief 22 K6. The climate rail reads the port call sequence the
    // repository holds: port and disembark days, deduplicated, in order.
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    PrepareViewModel prepare(&fake);

    auto ports = prepare.portModel();
    QVERIFY(ports != nullptr);
    QCOMPARE(ports->rowCount(), 10);
    const QStringList expected = {
        QStringLiteral("Halifax"), QStringLiteral("Sydney NS"),
        QStringLiteral("Ponta Delgada"), QStringLiteral("Madeira"),
        QStringLiteral("Gibraltar"), QStringLiteral("Motril"),
        QStringLiteral("Melilla"), QStringLiteral("Ibiza"),
        QStringLiteral("Palma de Mallorca"), QStringLiteral("Barcelona")
    };
    for (int i = 0; i < expected.size(); ++i) {
        QCOMPARE(ports->data(ports->index(i, 0), PortListModel::PortNameRole),
                 expected.at(i));
    }
    QCOMPARE(ports->roleNames().value(PortListModel::PortNameRole),
             QByteArray("portName"));
    QCOMPARE(ports->roleNames().value(PortListModel::CountryRole),
             QByteArray("country"));
    // A repeated call stays a single card.
    fake.setDayRows(escapeDays());
    fake.setDayRows(escapeDays());
    prepare.refresh();
    QCOMPARE(ports->rowCount(), 10);
}

void TstPrepareViewModel::portModelEmptyWithoutRepositoryOrTrip()
{
    PrepareViewModel prepareNull(static_cast<ITripRepository *>(nullptr));
    QVERIFY(prepareNull.portModel() != nullptr);
    QCOMPARE(prepareNull.portModel()->rowCount(), 0);

    FakeTripRepository empty;
    PrepareViewModel prepareEmpty(&empty);
    QCOMPARE(prepareEmpty.portModel()->rowCount(), 0);
}

void TstPrepareViewModel::goldenVectorsMatchThePack()
{
    QFile file(QString::fromUtf8(TP_REPO_ROOT) + QStringLiteral("/kit/data/entry_rules/vectors.json"));
    QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(file.fileName()));
    const QJsonArray cases = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("cases")).toArray();
    QVERIFY(!cases.isEmpty());
    for (const QJsonValue &row : cases) {
        const QJsonObject item = row.toObject();
        const QDate tripEnd = QDate::fromString(item.value(QStringLiteral("trip_end")).toString(), Qt::ISODate);
        QVector<DayRow> days;
        // The vector's trip_end is the last day of the trip: the view model
        // takes the latest day as the trip end, so the days run up to it.
        const QJsonArray countries = item.value(QStringLiteral("countries")).toArray();
        int offset = -(countries.size() - 1);
        for (const QJsonValue &country : countries) {
            days.append(day(tripEnd.addDays(offset), QStringLiteral("port"), QStringLiteral("Call"), country.toString()));
            offset++;
        }
        FakeTripRepository fake;
        fake.setDayRows(days);
        PrepareViewModel prepare(&fake);
        prepare.setNationality(item.value(QStringLiteral("nationality")).toString());
        prepare.setPassportExpiry(QDate::fromString(item.value(QStringLiteral("passport_expiry")).toString(), Qt::ISODate));
        auto model = prepare.requirementModel();
        const QJsonArray want = item.value(QStringLiteral("rows")).toArray();
        QCOMPARE(model->rowCount(), want.size());
        for (int i = 0; i < want.size(); ++i) {
            const QJsonObject expected = want.at(i).toObject();
            const QModelIndex index = model->index(i, 0);
            QCOMPARE(model->data(index, RequirementListModel::CountryRole).toString(),
                     expected.value(QStringLiteral("country")).toString());
            QCOMPARE(model->data(index, RequirementListModel::RequirementTypeRole).toString(),
                     expected.value(QStringLiteral("requirement_type")).toString());
            QCOMPARE(model->data(index, RequirementListModel::StatusRole).toString(),
                     expected.value(QStringLiteral("status")).toString());
            QCOMPARE(model->data(index, RequirementListModel::ChipRole).toString(),
                     expected.value(QStringLiteral("chip_label")).toString());
            QCOMPARE(model->data(index, RequirementListModel::DetailsRole).toString(),
                     expected.value(QStringLiteral("details")).toString());
        }
    }
}

void TstPrepareViewModel::thePortListAnswersOnlyForARealRowAndKnownRole()
{
    PortListModel ports(nullptr);
    ports.setPorts({QStringLiteral("Halifax"), QStringLiteral("Sydney NS")},
                   {QStringLiteral("Canada"), QStringLiteral("Canada")});
    QCOMPARE(ports.rowCount(), 2);
    // A child row of a flat list does not exist.
    QCOMPARE(ports.rowCount(ports.index(0, 0)), 0);
    QCOMPARE(ports.data(ports.index(1, 0), PortListModel::CountryRole).toString(),
             QStringLiteral("Canada"));
    QCOMPARE(ports.data(ports.index(0, 0), PortListModel::PortNameRole).toString(),
             QStringLiteral("Halifax"));
    QVERIFY(!ports.data(ports.index(5, 0), PortListModel::PortNameRole).isValid());
    QVERIFY(!ports.data(QModelIndex(), PortListModel::PortNameRole).isValid());
    QVERIFY(!ports.data(ports.index(0, 0), Qt::DisplayRole).isValid());
}

void TstPrepareViewModel::theWhyLineNamesBothBagsAgainstTheirLimits()
{
    PrepareViewModel model(static_cast<QObject *>(nullptr));
    const QString line = model.luggageWhyLine();
    QVERIFY(line.contains(QStringLiteral("3.5 of 23.0 kg.")));
    QVERIFY(line.endsWith(QStringLiteral(" kg.")));
    QVERIFY(line.count(QStringLiteral(" of ")) == 2);
}

void TstPrepareViewModel::aWindyDryPortShowsTheWindBadge()
{
    PrepareViewModel model(static_cast<QObject *>(nullptr));
    // Ponta Delgada: 40% rain, 25 km/h. Under the rain line, over the wind line.
    QCOMPARE(model.climateBadgeText(QStringLiteral("Ponta Delgada")),
             QString::fromUtf8("\xF0\x9F\x92\xA8 25 km/h"));
}

void TstPrepareViewModel::persistedProfileLoadsAndLandDestinationsPopulateClimateRail()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());

    {
        PrepareViewModel writer(static_cast<ITripRepository *>(nullptr));
        writer.setProfilePersistenceEnabled(true);
        writer.setNationality(QStringLiteral("ca"));
        writer.setPassportExpiryIso(QStringLiteral("2029-05-20"));
        QCOMPARE(writer.nationality(), QStringLiteral("CA"));
        QCOMPARE(writer.passportExpiryIso(), QStringLiteral("2029-05-20"));
    }

    FakeTripRepository roadTrip;
    roadTrip.setDayRows({
        day(QDate(2026, 8, 1), QStringLiteral("drive"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
        day(QDate(2026, 8, 2), QStringLiteral("rest"), QStringLiteral("Barcelona"), QStringLiteral("Spain")),
    });

    PrepareViewModel reader(&roadTrip);
    reader.loadSavedProfile();
    QCOMPARE(reader.nationality(), QStringLiteral("CA"));
    QCOMPARE(reader.passportExpiryIso(), QStringLiteral("2029-05-20"));
    QCOMPARE(reader.portModel()->rowCount(), 2);
    QCOMPARE(reader.portModel()->data(reader.portModel()->index(0, 0), PortListModel::PortNameRole).toString(),
             QStringLiteral("Halifax"));
    QCOMPARE(reader.portModel()->data(reader.portModel()->index(1, 0), PortListModel::PortNameRole).toString(),
             QStringLiteral("Barcelona"));
}

QTEST_MAIN(TstPrepareViewModel)
#include "tst_prepare_view_model.moc"

void TstPrepareViewModel::luggageAndClimateLines()
{
    PrepareViewModel model(static_cast<QObject *>(nullptr));
    QCOMPARE(model.checkedWeightLine(), QStringLiteral("3.5 kg"));
    QVERIFY(qAbs(model.luggageRatio() - (3.5 / 23.0)) < 0.0001);
    model.setMetric(false);
    QVERIFY(model.checkedWeightLine().endsWith(QStringLiteral(" lb")));
    model.setMetric(true);
    QCOMPARE(model.climateBadgeText(QStringLiteral("Halifax")),
             QString::fromUtf8("\xF0\x9F\x8C\xA7 60%"));
    QCOMPARE(model.climateBadgeText(QStringLiteral("Barcelona")),
             QString::fromUtf8("\xE2\x98\x80 40%"));
    QCOMPARE(model.climateTempLine(QStringLiteral("Halifax")),
             QString::fromUtf8("8\xC2\xB0\xE2\x80\x93" "15\xC2\xB0" "C"));
}
