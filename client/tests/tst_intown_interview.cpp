#include <QDir>
#include <QFile>
#include <QObject>
#include <QTest>
#include <QTemporaryDir>

#include "InTownInterviewSession.h"
#include "InTownPack.h"
#include "TasteProfile.h"
#include "TasteProfileService.h"

// Brief 20 PR 2, K3/K4/K8/K34. The on-device interview: the pack drives the
// questions, the session projects answers onto the T4 taste profile exactly
// once, and nothing private ever reaches the trip-visible interests row.

namespace {

QString packPath()
{
    return QDir(QStringLiteral(TP_REPO_ROOT))
        .filePath(QStringLiteral("kit/data/intown/packs/2026.08.1.json"));
}

} // namespace

class tst_intown_interview : public QObject
{
    Q_OBJECT

private slots:
    void packLoadsFourteenQuestions();
    void promptsStayUnderTwelveWords();
    void closedVocabulariesLoadFromThePack();
    void vetoOnCantBoundsTheCantTap();
    void missingPackIsEmpty();
    void aPlaceOutsideThePackIsAMiss();
    void anHourOutsideTheDayIsBlank();

    void firstChipsBecomeInterests();
    void unknownTagIsRefused();
    void rankReordersInterests();
    void moodChoiceJoinsInterests();
    void lunchStyleJoinsInterests();
    void hardNoRoutesToHardFood();
    void preferenceRoutesToSoftFood();
    void likedFoodNeverJoinsHardFood();
    void spoilerStaysSoftUnlessRuledOut();
    void walkLimitClampsToPackBounds();
    void splitChoiceProjects();
    void pairAndNotesStayPersonal();
    void tripInterestsCarryTagsAndSplitOnly();

    void saveAndReloadRoundTrip();
    void hasProfileFollowsTheSavedRow();

    void inactiveAndWrongControlsAreRefused();
    void chipRemovalAndRankCap();
    void retreatAndStoredNumber();
    void mobilityAndLikedFoodProject();
    void missingQuestionDoesNotInventMobility();
};

void tst_intown_interview::packLoadsFourteenQuestions()
{
    const InTownPack pack = InTownPack::load(packPath());
    QCOMPARE(pack.interview.questions.size(), 14); // K3: 14 questions
    QCOMPARE(pack.interview.questions.at(0).id, 1);
    QCOMPARE(pack.interview.questions.at(13).id, 14);
    QCOMPARE(pack.interview.questions.at(0).type, QStringLiteral("chips"));
    QCOMPARE(pack.interview.questions.at(1).type, QStringLiteral("rank"));
    QCOMPARE(pack.interview.questions.at(2).type, QStringLiteral("choice"));
    QCOMPARE(pack.interview.questions.at(9).type, QStringLiteral("number"));
}

void tst_intown_interview::promptsStayUnderTwelveWords()
{
    // Brief 20 interview table: screen prompt is <= 12 words.
    const InTownPack pack = InTownPack::load(packPath());
    for (const InterviewQuestion &q : pack.interview.questions)
        QVERIFY2(q.prompt.split(QLatin1Char(' ')).size() <= 12,
                 qPrintable(QStringLiteral("prompt too long: %1").arg(q.prompt)));
}

void tst_intown_interview::closedVocabulariesLoadFromThePack()
{
    // K34: the closed vocabularies the host refuses to exceed.
    const InTownPack pack = InTownPack::load(packPath());
    QCOMPARE(pack.interview.interestTags.size(), 11);
    QCOMPARE(pack.interview.cuisineTags.size(), 10);
    QCOMPARE(pack.interview.activityTags.size(), 10);
    QVERIFY(pack.interview.interestTags.contains(QStringLiteral("town")));
    QVERIFY(pack.interview.cuisineTags.contains(QStringLiteral("shellfish")));
    QVERIFY(pack.interview.activityTags.contains(QStringLiteral("stairs")));
}

void tst_intown_interview::vetoOnCantBoundsTheCantTap()
{
    // K8/K44: a Can't tap writes home-scope tags only where the pack marks
    // veto_on_cant true (v1: stairs, hills, cuisine names).
    const InTownPack pack = InTownPack::load(packPath());
    QVERIFY(pack.interview.vetoOnCant.value(QStringLiteral("stairs")));
    QVERIFY(pack.interview.vetoOnCant.value(QStringLiteral("hills")));
    QVERIFY(pack.interview.vetoOnCant.value(QStringLiteral("shellfish")));
    QVERIFY(!pack.interview.vetoOnCant.value(QStringLiteral("outdoor")));
    QVERIFY(!pack.interview.vetoOnCant.value(QStringLiteral("beach")));
    QVERIFY(!pack.interview.vetoOnCant.value(QStringLiteral("museum")));
}

void tst_intown_interview::missingPackIsEmpty()
{
    // A miss never invents: an unreadable pack loads empty and the interview
    // never starts on an empty pack.
    QVERIFY(InTownPack::load(QStringLiteral("/nonexistent/pack.json")).isEmpty());
}

void tst_intown_interview::aPlaceOutsideThePackIsAMiss()
{
    const InTownPack pack = InTownPack::load(packPath());
    QVERIFY(pack.findPlace(QStringLiteral("Halifax"), QStringLiteral("Canada")));
    QVERIFY(!pack.findPlace(QStringLiteral("Nowhere"), QStringLiteral("Canada")));
}

void tst_intown_interview::anHourOutsideTheDayIsBlank()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile file(dir.filePath(QStringLiteral("pack.json")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write(R"({
      "places": [{
        "place_name": "X",
        "country": "Y",
        "options": [{ "id": "a", "hours_open": 0, "hours_close": 1500, "tags": ["walk"] }]
      }],
      "interview": {
        "questions": [{ "id": 1, "target": "other", "options": {"Yes": false, "No": "no"} }]
      }
    })") > 0);
    file.close();

    const InTownPack pack = InTownPack::load(file.fileName());
    QCOMPARE(pack.places.size(), 1);
    QCOMPARE(pack.places.first().options.first().hoursOpen, QString());
    QCOMPARE(pack.places.first().options.first().hoursClose, QString());
    QCOMPARE(pack.interview.questions.size(), 1);
    QVERIFY(pack.interview.questions.first().chips.isEmpty());
    QCOMPARE(pack.interview.questions.first().optionValues.value(QStringLiteral("Yes")),
             QStringLiteral("false"));
    QCOMPARE(pack.interview.questions.first().optionValues.value(QStringLiteral("No")),
             QStringLiteral("no"));
}

void tst_intown_interview::firstChipsBecomeInterests()
{
    // Q1 chips -> interest_tags (T2 trip-visible).
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));

    QCOMPARE(session.currentQuestion().id, 1);
    QVERIFY(session.isActive());
    session.toggleChip(QStringLiteral("museum"));
    session.toggleChip(QStringLiteral("market"));
    const TasteProfile profile = session.buildProfile();
    QCOMPARE(profile.interestTags, (QStringList{QStringLiteral("museum"), QStringLiteral("market")}));
    QVERIFY(session.answersJson().value(QStringLiteral("1")).toArray().contains(QStringLiteral("museum")));
}

void tst_intown_interview::unknownTagIsRefused()
{
    // K34: host validates projected interest_tags against the pack map, so the
    // projection itself refuses anything outside the closed list.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    session.toggleChip(QStringLiteral("casinos"));
    QVERIFY(!session.answersJson().value(QStringLiteral("1")).toArray().contains(QStringLiteral("casinos")));
    QVERIFY(session.buildProfile().interestTags.isEmpty());
}

void tst_intown_interview::rankReordersInterests()
{
    // Q2: rank up to 3 - ranked interests lead the trip-visible list.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    // Q1
    session.toggleChip(QStringLiteral("museum"));
    session.toggleChip(QStringLiteral("beach"));
    session.toggleChip(QStringLiteral("market"));
    session.advance();
    // Q2 ranks beach first, then museum
    QCOMPARE(session.currentQuestion().id, 2);
    session.toggleChip(QStringLiteral("beach"));
    session.toggleChip(QStringLiteral("museum"));
    const TasteProfile profile = session.buildProfile();
    QCOMPARE(profile.interestTags.first(), QStringLiteral("beach"));
    QCOMPARE(profile.interestTags.at(1), QStringLiteral("museum"));
    QVERIFY(profile.interestTags.contains(QStringLiteral("market")));
}

void tst_intown_interview::moodChoiceJoinsInterests()
{
    // Q4: lively square or a quiet street -> one more interest tag.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 4)
        session.advance();
    session.setChoice(QStringLiteral("quiet"));
    QVERIFY(session.buildProfile().interestTags.contains(QStringLiteral("quiet")));
}

void tst_intown_interview::lunchStyleJoinsInterests()
{
    // Q8: sit-down or quick -> interest tag.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 8)
        session.advance();
    session.setChoice(QStringLiteral("sit-down"));
    QVERIFY(session.buildProfile().interestTags.contains(QStringLiteral("sitdown_lunch")));
}

void tst_intown_interview::hardNoRoutesToHardFood()
{
    // Q6 + Q7: "hard no" -> hard_food (K8). A hard tag must not also sit in soft.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 6)
        session.advance();
    session.toggleChip(QStringLiteral("shellfish"));
    session.advance(); // Q7
    session.setChoice(QStringLiteral("hard no"));
    const TasteProfile profile = session.buildProfile();
    QVERIFY(profile.hardFood.contains(QStringLiteral("shellfish")));
    QVERIFY(!profile.softFood.contains(QStringLiteral("shellfish")));
}

void tst_intown_interview::preferenceRoutesToSoftFood()
{
    // Q6 + Q7: "preference" -> soft_food.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 6)
        session.advance();
    session.toggleChip(QStringLiteral("spicy"));
    session.advance();
    session.setChoice(QStringLiteral("preference"));
    const TasteProfile profile = session.buildProfile();
    QVERIFY(profile.softFood.contains(QStringLiteral("spicy")));
    QVERIFY(profile.hardFood.isEmpty());
}

void tst_intown_interview::likedFoodNeverJoinsHardFood()
{
    // Q5 likes land soft; a Q6/Q7 hard no on the same cuisine wins.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 5)
        session.advance();
    session.toggleChip(QStringLiteral("fish")); // like it
    session.advance(); // Q6
    session.toggleChip(QStringLiteral("fish")); // also will not eat it
    session.advance(); // Q7
    session.setChoice(QStringLiteral("hard no"));
    const TasteProfile profile = session.buildProfile();
    QVERIFY(profile.hardFood.contains(QStringLiteral("fish")));
    QVERIFY(!profile.softFood.contains(QStringLiteral("fish")));
}

void tst_intown_interview::spoilerStaysSoftUnlessRuledOut()
{
    // Q9 -> soft_activity unless Q11 already promoted the tag (K8).
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 9)
        session.advance();
    session.toggleChip(QStringLiteral("queue")); // soft only
    session.toggleChip(QStringLiteral("boat"));  // will be promoted
    session.advance(); // Q10 number - untouched
    session.advance(); // Q11
    session.toggleChip(QStringLiteral("boat"));
    const TasteProfile profile = session.buildProfile();
    QVERIFY(profile.hardActivity.contains(QStringLiteral("boat")));
    QVERIFY(!profile.softActivity.contains(QStringLiteral("boat")));
    QVERIFY(profile.softActivity.contains(QStringLiteral("queue")));
}

void tst_intown_interview::walkLimitClampsToPackBounds()
{
    // Q10: max_walk_min 5-40, default 20 (T4 only).
    InTownPack pack = InTownPack::load(packPath());
    QCOMPARE(pack.interview.questions.at(9).numberMin, 5);
    QCOMPARE(pack.interview.questions.at(9).numberMax, 40);
    QCOMPARE(pack.interview.questions.at(9).numberDefault, 20);

    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 10)
        session.advance();
    session.setNumber(3);
    QCOMPARE(session.buildProfile().maxWalkMin, 5);
    session.setNumber(99);
    QCOMPARE(session.buildProfile().maxWalkMin, 40);
    session.setNumber(20);
    QCOMPARE(session.buildProfile().maxWalkMin, 20);
}

void tst_intown_interview::splitChoiceProjects()
{
    // Q12: yes/sometimes -> split_ok true; rather not -> false.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 12)
        session.advance();
    session.setChoice(QStringLiteral("rather not"));
    QVERIFY(!session.buildProfile().splitOk);
    session.setChoice(QStringLiteral("yes"));
    QVERIFY(session.buildProfile().splitOk);
}

void tst_intown_interview::pairAndNotesStayPersonal()
{
    // Q13/Q14 land on the T4 row only; the trip-visible interests row
    // (K5) must not carry them.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 13)
        session.advance();
    session.setText(QStringLiteral("Jill"));
    session.advance();
    session.setText(QStringLiteral("Seats in shade."));
    const TasteProfile profile = session.buildProfile();
    QCOMPARE(profile.pairWith, QStringLiteral("Jill"));
    QCOMPARE(profile.notes, QStringLiteral("Seats in shade."));

    const QJsonObject interests = profile.toTripInterestsJson();
    QVERIFY(!interests.contains(QStringLiteral("pair_with")));
    QVERIFY(!interests.contains(QStringLiteral("notes")));
    QVERIFY(!interests.contains(QStringLiteral("hard_food")));
    QVERIFY(!interests.contains(QStringLiteral("mobility")));
    QVERIFY(!interests.contains(QStringLiteral("max_walk_min")));
}

void tst_intown_interview::tripInterestsCarryTagsAndSplitOnly()
{
    // K5: T2 intown_interests is interest_tags[] + split_ok, nothing else.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    session.toggleChip(QStringLiteral("cafe"));
    const QJsonObject interests = session.buildProfile().toTripInterestsJson();
    QCOMPARE(interests.size(), 2);
    QCOMPARE(interests.value(QStringLiteral("interest_tags")).toArray().first().toString(),
             QStringLiteral("cafe"));
    QCOMPARE(interests.value(QStringLiteral("split_ok")).toBool(), true);
}

void tst_intown_interview::saveAndReloadRoundTrip()
{
    // PR 2: JsonFileStore session - the profile survives the process.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TasteProfileService service(dir.path());

    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("jill"));
    session.toggleChip(QStringLiteral("museum"));
    while (session.currentQuestion().id != 6)
        session.advance();
    session.toggleChip(QStringLiteral("shellfish"));
    session.advance(); // Q7
    session.setChoice(QStringLiteral("hard no"));
    QVERIFY(service.saveProfile(session.buildProfile()));

    const TasteProfile loaded = service.loadProfile(QStringLiteral("jill"));
    QCOMPARE(loaded.interestTags, (QStringList{QStringLiteral("museum")}));
    QCOMPARE(loaded.hardFood, (QStringList{QStringLiteral("shellfish")}));
}

void tst_intown_interview::inactiveAndWrongControlsAreRefused()
{
    // A session that never started, and the wrong control for the question
    // on screen, both leave the answers untouched.
    InTownInterviewSession idle;
    idle.toggleChip(QStringLiteral("museum"));
    idle.setChoice(QStringLiteral("quiet"));
    idle.setNumber(10);
    idle.setText(QStringLiteral("x"));
    idle.advance();
    idle.retreat();
    QVERIFY(!idle.isActive());
    QCOMPARE(idle.currentNumber(), 0);
    QVERIFY(idle.answersJson().isEmpty());

    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    session.setChoice(QStringLiteral("quiet"));
    session.setNumber(10);
    session.setText(QStringLiteral("x"));
    QVERIFY(session.answersJson().isEmpty());

    while (session.currentQuestion().id != 3)
        session.advance();
    session.toggleChip(QStringLiteral("museum"));
    session.setNumber(10);
    session.setText(QStringLiteral("x"));
    session.setChoice(QStringLiteral("not-a-choice"));
    QCOMPARE(session.buildProfile().mobility, QStringLiteral("moderate"));
    QVERIFY(session.answersJson().value(QStringLiteral("3")).isUndefined());
}

void tst_intown_interview::chipRemovalAndRankCap()
{
    // A second tap drops the chip. Q2 accepts at most three, and removing
    // the later one walks past the one that stays.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    session.toggleChip(QStringLiteral("museum"));
    session.toggleChip(QStringLiteral("museum"));
    QVERIFY(!session.answersJson().value(QStringLiteral("1")).toArray().contains(QStringLiteral("museum")));

    session.advance();
    QCOMPARE(session.currentQuestion().type, QStringLiteral("rank"));
    session.toggleChip(QStringLiteral("beach"));
    session.toggleChip(QStringLiteral("museum"));
    session.toggleChip(QStringLiteral("market"));
    session.toggleChip(QStringLiteral("cafe"));
    QCOMPARE(session.answersJson().value(QStringLiteral("2")).toArray().size(), 3);
    session.toggleChip(QStringLiteral("museum"));
    const QJsonArray ranked = session.answersJson().value(QStringLiteral("2")).toArray();
    QCOMPARE(ranked.size(), 2);
    QCOMPARE(ranked.at(0).toString(), QStringLiteral("beach"));
    QCOMPARE(ranked.at(1).toString(), QStringLiteral("market"));
}

void tst_intown_interview::retreatAndStoredNumber()
{
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    session.retreat();
    QCOMPARE(session.currentQuestion().id, 1);

    while (session.currentQuestion().id != 10)
        session.advance();
    QCOMPARE(session.numberValueOrDefault(), 20);
    session.setNumber(3);
    QCOMPARE(session.numberValueOrDefault(), 5);
    session.retreat();
    QCOMPARE(session.currentQuestion().id, 9);
    session.advance();
    while (session.currentQuestion().id != 14)
        session.advance();
    session.advance();
    QCOMPARE(session.currentQuestion().id, 14);
}

void tst_intown_interview::mobilityAndLikedFoodProject()
{
    // Q3's choice is the mobility word. Q5 likes land in soft food when
    // Q7 never promotes them to a hard no.
    InTownPack pack = InTownPack::load(packPath());
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    while (session.currentQuestion().id != 3)
        session.advance();
    session.setChoice(QStringLiteral("love it"));
    while (session.currentQuestion().id != 5)
        session.advance();
    session.toggleChip(QStringLiteral("fish"));
    const TasteProfile profile = session.buildProfile();
    QCOMPARE(profile.mobility, QStringLiteral("high"));
    QVERIFY(profile.softFood.contains(QStringLiteral("fish")));
    QVERIFY(profile.hardFood.isEmpty());
}

void tst_intown_interview::missingQuestionDoesNotInventMobility()
{
    // buildProfile looks up questions by id. A pack that lacks Q3 does not
    // invent a mobility word.
    InTownPack pack = InTownPack::load(packPath());
    for (int i = 0; i < pack.interview.questions.size(); ++i) {
        if (pack.interview.questions.at(i).id == 3) {
            pack.interview.questions.removeAt(i);
            break;
        }
    }
    InTownInterviewSession session;
    session.reset(pack.interview, QStringLiteral("kelby"));
    QCOMPARE(session.buildProfile().mobility, QStringLiteral("moderate"));
}

void tst_intown_interview::hasProfileFollowsTheSavedRow()
{
    // K3: first open with no profile starts the interview.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TasteProfileService service(dir.path());
    QVERIFY(!service.hasProfile(QStringLiteral("kelby")));

    TasteProfile profile;
    profile.travelerId = QStringLiteral("kelby");
    profile.interestTags = QStringList{QStringLiteral("town")};
    QVERIFY(service.saveProfile(profile));
    QVERIFY(service.hasProfile(QStringLiteral("kelby")));
}

QTEST_MAIN(tst_intown_interview)
#include "tst_intown_interview.moc"
