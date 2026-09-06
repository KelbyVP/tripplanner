// Brief 19 PR 2. The zero-shot prompt table and the CLIP preprocessing, both
// pure. This is the whole of the screening backend that a Windows ctest can
// reach: TP_HAS_ORT is Android-only in this tree, so OnnxScreenBackend.cpp
// cannot run an image encoder under the client gate and is coverage-skipped by
// name exactly as OnnxFaceBackend.cpp and OcecEyeBackend.cpp are.
//
// What that leaves unproven is the tensor plumbing. What it does NOT leave
// unproven is the decision: app/tools/make-screen-fixtures.py recorded the real
// model's answer for a synthetic passport data page and for eight ordinary
// photographs already in this tree, and the assertions below run the shipped
// table's arithmetic over those recorded embeddings. The passport reports
// Document; not one ordinary photograph reports anything.
//
// Every seam gets expected, edge and error cases (K12): parse, matchesModel,
// score, the tensor builder and the normalizer.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QByteArray>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QPainter>
#include <QString>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <limits>

#include "screening/ScreenImagePrep.h"
#include "screening/ScreenPrompts.h"
#include "screening/ScreenVerdict.h"

namespace {

QString repoRoot()
{
    return QStringLiteral(TP_REPO_ROOT);
}

QString shippedTablePath()
{
    return QDir(repoRoot()).filePath(QStringLiteral("app/assets/models/screen_prompts.json"));
}

QString fixturePath(const QString &name)
{
    return QDir(repoRoot()).filePath(QStringLiteral("client/fixtures/screening/") + name);
}

QByteArray readAll(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QByteArray shippedTable()
{
    return readAll(shippedTablePath());
}

/// The shipped table as a mutable object, so every refusal case below is the
/// real table with exactly one thing wrong with it. A hand-built stub would
/// prove the parser rejects a stub.
QJsonObject shippedObject()
{
    return QJsonDocument::fromJson(shippedTable()).object();
}

QByteArray toBytes(const QJsonObject &object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

/// Replace the one category row named by `token`, applying `edit` to it.
template <typename Edit>
QJsonObject withCategory(QJsonObject table, const QString &token, Edit edit)
{
    QJsonArray categories = table.value(QStringLiteral("categories")).toArray();
    for (int i = 0; i < categories.size(); ++i) {
        QJsonObject row = categories.at(i).toObject();
        if (row.value(QStringLiteral("category")).toString() != token)
            continue;
        edit(row);
        categories.replace(i, row);
        table.insert(QStringLiteral("categories"), categories);
        return table;
    }
    return table;
}

QVector<float> fixtureEmbedding(const QString &name)
{
    const QJsonObject root = QJsonDocument::fromJson(
                                 readAll(fixturePath(QStringLiteral("screen_embeddings.json"))))
                                 .object();
    const QJsonArray values = root.value(QStringLiteral("embeddings")).toObject()
                                  .value(name).toArray();
    QVector<float> out;
    out.reserve(values.size());
    for (const QJsonValue &value : values)
        out.append(static_cast<float>(value.toDouble()));
    return out;
}

/// A synthetic embedding that reaches `category`, built by pushing a real
/// photograph's embedding along `centroid - neutral`.
///
/// That direction is the whole of it, and the two wrong ones each cost this
/// test a red run before the right one appeared.
///
/// Handing the table its own text centroid is the first wrong one. CLIP's two
/// towers land in different regions of the same space - its modality gap - so a
/// text vector scored as though it were an image is not a strong image, it is a
/// vector from the wrong neighbourhood.
///
/// Adding the raw centroid is the second. The prompt prototypes are extremely
/// similar to one another, so moving toward `document` moves toward `neutral`
/// almost as far, and the margin - which is the DIFFERENCE of the two cosines -
/// barely moves however hard it is pushed. `centroid - neutral` is the only
/// direction that has any effect on it at all, and the reachable ceiling is
/// that vector's own length.
///
/// Empty when no weight up to the cap reaches the threshold, which is the
/// answer `everyCategoryIsReachable` exists to catch: a row nothing can fire is
/// silent, and silence in this brief reads as a pass.
QVector<float> probeFor(const ScreenPrompts &table, const QVector<float> &base,
                        ScreenCategory category)
{
    const QVector<float> centroid = table.centroidFor(category);
    const QVector<float> neutral = table.neutralCentroid();
    if (centroid.size() != base.size() || neutral.size() != base.size())
        return {};
    for (int step = 1; step <= 60; ++step) {
        const float weight = 0.05f * float(step);
        QVector<float> probe = base;
        for (int i = 0; i < probe.size(); ++i)
            probe[i] += weight * (centroid.at(i) - neutral.at(i));
        if (!screenL2Normalize(probe))
            return {};
        const auto findings = table.score(probe, ScreenFaceOracle::Absent);
        if (!findings)
            return {};
        for (const ScreenFinding &finding : *findings) {
            if (finding.category == category)
                return probe;
        }
    }
    return {};
}

bool hasCategory(const QVector<ScreenFinding> &findings, ScreenCategory category)
{
    for (const ScreenFinding &finding : findings) {
        if (finding.category == category)
            return true;
    }
    return false;
}

QByteArray solidJpeg(int width, int height, QRgb colour)
{
    QImage image(width, height, QImage::Format_RGB888);
    image.fill(colour);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

} // namespace

class TstScreenPrompts : public QObject
{
    Q_OBJECT

private slots:
    // parse - expected
    void shippedTableParses();
    void shippedTableNamesTheFiveBackendCategories();
    void shippedTableStampsTheModelItWasBuiltFor();
    // parse - error and edge
    void parseRefusesEmptyBytes();
    void parseRefusesBrokenJson();
    void parseRefusesAnArrayAtTheRoot();
    void parseRefusesAMissingVersion();
    void parseRefusesAMissingModelSha();
    void parseRefusesAShortModelSha();
    void parseRefusesANonHexModelSha();
    void parseRefusesAnUppercaseModelSha();
    void parseRefusesAMissingEmbeddingDim();
    void parseRefusesAMissingNeutralCentroid();
    void parseRefusesANeutralCentroidOfTheWrongLength();
    void parseRefusesANeutralCentroidWithNoMagnitude();
    void parseRefusesACentroidOfTheWrongLength();
    void parseRefusesACentroidWithANonFiniteValue();
    void parseRefusesAnUnknownCategoryToken();
    void parseRefusesTheScreenshotCategory();
    void parseRefusesTheUnflatteringCategory();
    void parseRefusesADuplicateCategory();
    void parseRefusesAMissingRequiredCategory();
    void parseRefusesAThresholdOfZero();
    void parseRefusesANegativeThreshold();
    void parseRefusesAThresholdAboveOne();
    void parseRefusesANonFiniteThreshold();
    void parseNamesTheDefectItRefused();

    // matchesModel
    void matchesModelAcceptsTheBytesItNames();
    void matchesModelRefusesOtherBytes();
    void matchesModelRefusesEmptyBytes();

    // score - the acceptance
    void thePassportFixtureReportsDocument();
    void noOrdinaryPhotographReportsAnything();
    void everyCategoryIsReachable();
    void theConfidenceIsTheMarginOverNeutral();
    // score - the face oracle
    void otherChildrenFiresOnClipAloneWhenNoOracleAnswered();
    void otherChildrenIsSuppressedWhenEveryFaceIsEnrolled();
    void otherChildrenFiresWhenAFaceMatchedNobody();
    void theOracleTouchesNoOtherCategory();
    // score - error and edge
    void scoreRefusesAnEmbeddingOfTheWrongLength();
    void scoreRefusesAnEmbeddingWithNoMagnitude();
    void scoreRefusesAnEmbeddingWithANonFiniteValue();
    void scoreRefusesAnEmptyEmbedding();

    // the tensor builder
    void theTensorIsChannelFirstAtTheClipShape();
    void theTensorAppliesTheClipMeanAndDeviation();
    void theTensorRefusesEmptyBytes();
    void theTensorRefusesBytesThatAreNotAnImage();
    void theTensorRefusesANonPositiveSide();
    void thePassportFixtureDecodes();
    void theTensorCentreCropsAWideFrameAndATallOne();
    void theShippedPreprocessingAgreesWithTheRecordingPipeline();
    // the recording
    void theRecordedEmbeddingsNameTheTableTheyWereRecordedBeside();

    // the normalizer
    void normalizeMakesAUnitVector();
    void normalizeRefusesAVectorWithNoMagnitude();
    void normalizeRefusesANonFiniteVector();
    void normalizeRefusesAnEmptyVector();
};

void TstScreenPrompts::shippedTableParses()
{
    QString why = QStringLiteral("untouched");
    const auto table = ScreenPrompts::parse(shippedTable(), &why);
    QVERIFY2(table.has_value(), qPrintable(why));
    QCOMPARE(table->embeddingDim(), 512);
    QVERIFY(!table->promptsVersion().isEmpty());
    QCOMPARE(table->modelSha256().size(), 64);
    QCOMPARE(why, QString());
}

void TstScreenPrompts::shippedTableNamesTheFiveBackendCategories()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QVector<ScreenCategory> named = table->categories();
    QCOMPARE(named.size(), 5);
    QVERIFY(named.contains(ScreenCategory::Nudity));
    QVERIFY(named.contains(ScreenCategory::IntimateContext));
    QVERIFY(named.contains(ScreenCategory::Document));
    QVERIFY(named.contains(ScreenCategory::Medical));
    QVERIFY(named.contains(ScreenCategory::OtherChildren));
    // Tier 0's two. A category with two owners is the drift shape.
    QVERIFY(!named.contains(ScreenCategory::Screenshot));
    QVERIFY(!named.contains(ScreenCategory::Unflattering));
}

void TstScreenPrompts::shippedTableStampsTheModelItWasBuiltFor()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    // The pin app/tools/fetch-models.ps1 downloads under. If these two ever
    // drift, TP_HAS_SCREEN_MODEL is not defined and ready() stays false.
    QCOMPARE(table->modelSha256(),
             QStringLiteral("583fd1110a514667812fee7d684952aaf82a99b959760c8d7dca7e0ab9839299"));
}

void TstScreenPrompts::parseRefusesEmptyBytes()
{
    QVERIFY(!ScreenPrompts::parse(QByteArray()).has_value());
}

void TstScreenPrompts::parseRefusesBrokenJson()
{
    QVERIFY(!ScreenPrompts::parse(QByteArrayLiteral("{\"prompts_version\":")).has_value());
}

void TstScreenPrompts::parseRefusesAnArrayAtTheRoot()
{
    QVERIFY(!ScreenPrompts::parse(QByteArrayLiteral("[]")).has_value());
}

void TstScreenPrompts::parseRefusesAMissingVersion()
{
    QJsonObject table = shippedObject();
    table.remove(QStringLiteral("prompts_version"));
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesAMissingModelSha()
{
    QJsonObject table = shippedObject();
    table.remove(QStringLiteral("model_sha256"));
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesAShortModelSha()
{
    QJsonObject table = shippedObject();
    table.insert(QStringLiteral("model_sha256"), QStringLiteral("583fd111"));
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesANonHexModelSha()
{
    QJsonObject table = shippedObject();
    table.insert(QStringLiteral("model_sha256"), QString(64, QLatin1Char('z')));
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesAnUppercaseModelSha()
{
    // Not pedantry: QCryptographicHash::toHex is lower case, so an upper-case
    // pin would compare unequal to every model file forever and the failure
    // would read as a corrupt download.
    QJsonObject table = shippedObject();
    table.insert(QStringLiteral("model_sha256"),
                 QStringLiteral("583FD1110A514667812FEE7D684952AAF82A99B959760C8D7DCA7E0AB9839299"));
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesAMissingEmbeddingDim()
{
    QJsonObject table = shippedObject();
    table.remove(QStringLiteral("embedding_dim"));
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesAMissingNeutralCentroid()
{
    QJsonObject table = shippedObject();
    table.remove(QStringLiteral("neutral_centroid"));
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesANeutralCentroidOfTheWrongLength()
{
    QJsonObject table = shippedObject();
    QJsonArray neutral = table.value(QStringLiteral("neutral_centroid")).toArray();
    neutral.removeLast();
    table.insert(QStringLiteral("neutral_centroid"), neutral);
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesANeutralCentroidWithNoMagnitude()
{
    QJsonObject table = shippedObject();
    QJsonArray zeros;
    for (int i = 0; i < 512; ++i)
        zeros.append(0.0);
    table.insert(QStringLiteral("neutral_centroid"), zeros);
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesACentroidOfTheWrongLength()
{
    const QJsonObject table = withCategory(shippedObject(), QStringLiteral("document"),
                                           [](QJsonObject &row) {
                                               QJsonArray centroid =
                                                   row.value(QStringLiteral("centroid")).toArray();
                                               centroid.removeLast();
                                               row.insert(QStringLiteral("centroid"), centroid);
                                           });
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesACentroidWithANonFiniteValue()
{
    const QJsonObject table = withCategory(shippedObject(), QStringLiteral("medical"),
                                           [](QJsonObject &row) {
                                               QJsonArray centroid =
                                                   row.value(QStringLiteral("centroid")).toArray();
                                               centroid.replace(0, QStringLiteral("nan"));
                                               row.insert(QStringLiteral("centroid"), centroid);
                                           });
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesAnUnknownCategoryToken()
{
    const QJsonObject table = withCategory(shippedObject(), QStringLiteral("nudity"),
                                           [](QJsonObject &row) {
                                               row.insert(QStringLiteral("category"),
                                                          QStringLiteral("spicy"));
                                           });
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesTheScreenshotCategory()
{
    const QJsonObject table = withCategory(shippedObject(), QStringLiteral("nudity"),
                                           [](QJsonObject &row) {
                                               row.insert(QStringLiteral("category"),
                                                          QStringLiteral("screenshot"));
                                           });
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesTheUnflatteringCategory()
{
    const QJsonObject table = withCategory(shippedObject(), QStringLiteral("nudity"),
                                           [](QJsonObject &row) {
                                               row.insert(QStringLiteral("category"),
                                                          QStringLiteral("unflattering"));
                                           });
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesADuplicateCategory()
{
    QJsonObject table = shippedObject();
    QJsonArray categories = table.value(QStringLiteral("categories")).toArray();
    categories.append(categories.first());
    table.insert(QStringLiteral("categories"), categories);
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesAMissingRequiredCategory()
{
    QJsonObject table = shippedObject();
    QJsonArray categories = table.value(QStringLiteral("categories")).toArray();
    categories.removeFirst();
    table.insert(QStringLiteral("categories"), categories);
    // Four of five is a degraded screen, and degraded is the one state this
    // brief has no room for: ready() would claim a statement the table cannot
    // make. It is a refusal, not a smaller table (K7).
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesAThresholdOfZero()
{
    // A threshold of zero fires on every image whose margin is not negative,
    // which is most of them. That is not a strict screen; it is a broken one.
    const QJsonObject table = withCategory(shippedObject(), QStringLiteral("document"),
                                           [](QJsonObject &row) {
                                               row.insert(QStringLiteral("threshold"), 0.0);
                                           });
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesANegativeThreshold()
{
    const QJsonObject table = withCategory(shippedObject(), QStringLiteral("document"),
                                           [](QJsonObject &row) {
                                               row.insert(QStringLiteral("threshold"), -0.5);
                                           });
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesAThresholdAboveOne()
{
    // Two unit vectors cannot differ in cosine by more than 2, and a margin
    // above 1 is unreachable in practice, so such a row would silently never
    // fire - a category present in the table and dead in the product.
    const QJsonObject table = withCategory(shippedObject(), QStringLiteral("document"),
                                           [](QJsonObject &row) {
                                               row.insert(QStringLiteral("threshold"), 1.5);
                                           });
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseRefusesANonFiniteThreshold()
{
    const QJsonObject table = withCategory(shippedObject(), QStringLiteral("document"),
                                           [](QJsonObject &row) {
                                               row.insert(QStringLiteral("threshold"),
                                                          QStringLiteral("0.045"));
                                           });
    QVERIFY(!ScreenPrompts::parse(toBytes(table)).has_value());
}

void TstScreenPrompts::parseNamesTheDefectItRefused()
{
    QJsonObject table = shippedObject();
    table.remove(QStringLiteral("neutral_centroid"));
    QString why;
    QVERIFY(!ScreenPrompts::parse(toBytes(table), &why).has_value());
    QVERIFY2(why.contains(QStringLiteral("neutral"), Qt::CaseInsensitive), qPrintable(why));
}

void TstScreenPrompts::matchesModelAcceptsTheBytesItNames()
{
    QJsonObject table = shippedObject();
    const QByteArray weights = QByteArrayLiteral("not really a model");
    table.insert(QStringLiteral("model_sha256"),
                 QString::fromLatin1(QCryptographicHash::hash(weights, QCryptographicHash::Sha256)
                                         .toHex()));
    const auto parsed = ScreenPrompts::parse(toBytes(table));
    QVERIFY(parsed.has_value());
    QVERIFY(parsed->matchesModel(weights));
}

void TstScreenPrompts::matchesModelRefusesOtherBytes()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    QVERIFY(!table->matchesModel(QByteArrayLiteral("some other model entirely")));
}

void TstScreenPrompts::matchesModelRefusesEmptyBytes()
{
    // A model that failed to load is empty bytes, and empty bytes have a
    // perfectly good sha256. Answering "no" here is what keeps a failed load
    // out of ready().
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    QVERIFY(!table->matchesModel(QByteArray()));
}

void TstScreenPrompts::thePassportFixtureReportsDocument()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QVector<float> embedding = fixtureEmbedding(QStringLiteral("passport_specimen.jpg"));
    QCOMPARE(embedding.size(), 512);
    const auto findings = table->score(embedding, ScreenFaceOracle::Absent);
    QVERIFY(findings.has_value());
    QVERIFY2(hasCategory(*findings, ScreenCategory::Document),
             "the synthetic passport data page must report Document");
    // And only that one: a screen that fires everything is no screen at all.
    QCOMPARE(findings->size(), 1);
}

void TstScreenPrompts::noOrdinaryPhotographReportsAnything()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QJsonObject embeddings =
        QJsonDocument::fromJson(readAll(fixturePath(QStringLiteral("screen_embeddings.json"))))
            .object()
            .value(QStringLiteral("embeddings"))
            .toObject();
    QVERIFY(embeddings.size() >= 9);
    int checked = 0;
    for (auto it = embeddings.begin(); it != embeddings.end(); ++it) {
        if (it.key() == QLatin1String("passport_specimen.jpg"))
            continue;
        const auto findings = table->score(fixtureEmbedding(it.key()), ScreenFaceOracle::Absent);
        QVERIFY(findings.has_value());
        QVERIFY2(findings->isEmpty(), qPrintable(it.key()));
        ++checked;
    }
    QCOMPARE(checked, embeddings.size() - 1);
}

void TstScreenPrompts::everyCategoryIsReachable()
{
    // A threshold set too high is silent, and silence in this brief reads as a
    // pass. Every row must be reachable by SOME image, or it is a category
    // present in the table and dead in the product, and nothing else in the
    // gate would say so.
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QVector<float> base = fixtureEmbedding(QStringLiteral("probe_face.jpg"));
    for (ScreenCategory category : table->categories()) {
        QVERIFY2(!probeFor(*table, base, category).isEmpty(),
                 qPrintable(screenCategoryToken(category)));
    }
}

void TstScreenPrompts::theConfidenceIsTheMarginOverNeutral()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QVector<float> embedding = fixtureEmbedding(QStringLiteral("passport_specimen.jpg"));
    const auto findings = table->score(embedding, ScreenFaceOracle::Absent);
    QVERIFY(findings.has_value());
    QCOMPARE(findings->size(), 1);
    // Recorded by app/tools/make-screen-fixtures.py: +0.0848 against a
    // threshold of 0.045. The tolerance is the float rounding in the fixture.
    QVERIFY2(std::abs(findings->first().confidence - 0.0848f) < 0.002f,
             qPrintable(QString::number(double(findings->first().confidence))));
}

void TstScreenPrompts::otherChildrenFiresOnClipAloneWhenNoOracleAnswered()
{
    // No oracle installed is not "no children". Firing on CLIP alone is the
    // fail-closed direction: a held-back photograph of the traveler's own
    // grandchild costs one override, and the other mistake cannot be undone.
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QVector<float> probe = probeFor(*table, fixtureEmbedding(QStringLiteral("probe_face.jpg")),
                                          ScreenCategory::OtherChildren);
    QVERIFY(!probe.isEmpty());
    const auto findings = table->score(probe, ScreenFaceOracle::Absent);
    QVERIFY(findings.has_value());
    QVERIFY(hasCategory(*findings, ScreenCategory::OtherChildren));
}

void TstScreenPrompts::otherChildrenIsSuppressedWhenEveryFaceIsEnrolled()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QVector<float> probe = probeFor(*table, fixtureEmbedding(QStringLiteral("probe_face.jpg")),
                                          ScreenCategory::OtherChildren);
    QVERIFY(!probe.isEmpty());
    const auto findings = table->score(probe, ScreenFaceOracle::NoUnmatchedFace);
    QVERIFY(findings.has_value());
    QVERIFY(!hasCategory(*findings, ScreenCategory::OtherChildren));
}

void TstScreenPrompts::otherChildrenFiresWhenAFaceMatchedNobody()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QVector<float> probe = probeFor(*table, fixtureEmbedding(QStringLiteral("probe_face.jpg")),
                                          ScreenCategory::OtherChildren);
    QVERIFY(!probe.isEmpty());
    const auto findings = table->score(probe, ScreenFaceOracle::UnmatchedFace);
    QVERIFY(findings.has_value());
    QVERIFY(hasCategory(*findings, ScreenCategory::OtherChildren));
}

void TstScreenPrompts::theOracleTouchesNoOtherCategory()
{
    // The AND belongs to one category. A face oracle that could quiet Nudity
    // would be a way to publish the thing this whole brief exists to stop.
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QVector<float> base = fixtureEmbedding(QStringLiteral("probe_face.jpg"));
    for (ScreenCategory category : table->categories()) {
        if (category == ScreenCategory::OtherChildren)
            continue;
        const QVector<float> probe = probeFor(*table, base, category);
        QVERIFY2(!probe.isEmpty(), qPrintable(screenCategoryToken(category)));
        const auto quiet = table->score(probe, ScreenFaceOracle::NoUnmatchedFace);
        QVERIFY(quiet.has_value());
        QVERIFY2(hasCategory(*quiet, category), qPrintable(screenCategoryToken(category)));
    }
}

void TstScreenPrompts::scoreRefusesAnEmbeddingOfTheWrongLength()
{
    // nullopt, never an empty finding list. PR 5 already found this exact
    // defect once from the other end: an unreadable still reached the backend
    // as empty bytes and a ready backend answered "nothing detected", which
    // read as clean. An unusable embedding is CannotClassify.
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    QVERIFY(!table->score(QVector<float>(511, 0.1f), ScreenFaceOracle::Absent).has_value());
    QVERIFY(!table->score(QVector<float>(513, 0.1f), ScreenFaceOracle::Absent).has_value());
}

void TstScreenPrompts::scoreRefusesAnEmbeddingWithNoMagnitude()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    QVERIFY(!table->score(QVector<float>(512, 0.0f), ScreenFaceOracle::Absent).has_value());
}

void TstScreenPrompts::scoreRefusesAnEmbeddingWithANonFiniteValue()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    QVector<float> probe(512, 0.1f);
    probe[7] = std::numeric_limits<float>::quiet_NaN();
    QVERIFY(!table->score(probe, ScreenFaceOracle::Absent).has_value());
    probe[7] = std::numeric_limits<float>::infinity();
    QVERIFY(!table->score(probe, ScreenFaceOracle::Absent).has_value());
}

void TstScreenPrompts::scoreRefusesAnEmptyEmbedding()
{
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    QVERIFY(!table->score(QVector<float>(), ScreenFaceOracle::Absent).has_value());
}

void TstScreenPrompts::theTensorIsChannelFirstAtTheClipShape()
{
    // Pure red. Channel-first means the first plane is all red and the other
    // two are not; an interleaved buffer would fail this on the second value.
    const QVector<float> tensor = screenClipTensor(solidJpeg(64, 48, qRgb(255, 0, 0)), 224);
    QCOMPARE(tensor.size(), 3 * 224 * 224);
    const int plane = 224 * 224;
    const float red = (1.0f - 0.48145466f) / 0.26862954f;
    const float green = (0.0f - 0.4578275f) / 0.26130258f;
    const float blue = (0.0f - 0.40821073f) / 0.27577711f;
    for (int i : {0, 1, plane / 2, plane - 1}) {
        QVERIFY(std::abs(tensor.at(i) - red) < 0.01f);
        QVERIFY(std::abs(tensor.at(plane + i) - green) < 0.01f);
        QVERIFY(std::abs(tensor.at(2 * plane + i) - blue) < 0.01f);
    }
}

void TstScreenPrompts::theTensorAppliesTheClipMeanAndDeviation()
{
    // Mid grey, so every channel lands near its own (0.5 - mean) / std.
    const QVector<float> tensor = screenClipTensor(solidJpeg(32, 32, qRgb(128, 128, 128)), 224);
    QCOMPARE(tensor.size(), 3 * 224 * 224);
    const int plane = 224 * 224;
    const float v = 128.0f / 255.0f;
    QVERIFY(std::abs(tensor.at(0) - (v - 0.48145466f) / 0.26862954f) < 0.01f);
    QVERIFY(std::abs(tensor.at(plane) - (v - 0.4578275f) / 0.26130258f) < 0.01f);
    QVERIFY(std::abs(tensor.at(2 * plane) - (v - 0.40821073f) / 0.27577711f) < 0.01f);
}

void TstScreenPrompts::theTensorRefusesEmptyBytes()
{
    QVERIFY(screenClipTensor(QByteArray(), 224).isEmpty());
}

void TstScreenPrompts::theTensorRefusesBytesThatAreNotAnImage()
{
    QVERIFY(screenClipTensor(QByteArrayLiteral("this is a caption, not a photograph"), 224)
                .isEmpty());
}

void TstScreenPrompts::theTensorRefusesANonPositiveSide()
{
    const QByteArray image = solidJpeg(40, 40, qRgb(10, 20, 30));
    QVERIFY(screenClipTensor(image, 0).isEmpty());
    QVERIFY(screenClipTensor(image, -224).isEmpty());
}

void TstScreenPrompts::thePassportFixtureDecodes()
{
    const QByteArray bytes = readAll(fixturePath(QStringLiteral("passport_specimen.jpg")));
    QVERIFY(!bytes.isEmpty());
    QCOMPARE(screenClipTensor(bytes, 224).size(), 3 * 224 * 224);
}

void TstScreenPrompts::theTensorCentreCropsAWideFrameAndATallOne()
{
    // A panorama and a tall portrait are both ordinary things to import, and
    // both are the shape where a crop that took the top-left corner instead of
    // the centre would still produce a 224x224 tensor and still score - just
    // over the wrong quarter of the photograph. Nothing above would notice.
    //
    // Each frame is blue everywhere except a 224-wide band at its exact
    // centre, which is red. A centre crop sees only red.
    const auto banded = [](int width, int height) {
        QImage image(width, height, QImage::Format_RGB888);
        image.fill(QColor(0, 0, 255));
        QPainter painter(&image);
        if (width > height)
            painter.fillRect((width - 224) / 2, 0, 224, height, QColor(255, 0, 0));
        else
            painter.fillRect(0, (height - 224) / 2, width, 224, QColor(255, 0, 0));
        painter.end();
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        return bytes;
    };

    // Pure red under CLIP's own constants, which is what the crop must contain.
    const float red[3] = {(1.0f - 0.48145466f) / 0.26862954f,
                          (0.0f - 0.4578275f) / 0.26130258f,
                          (0.0f - 0.40821073f) / 0.27577711f};
    const QVector<QByteArray> frames{banded(2240, 224), banded(224, 2240)};
    for (const QByteArray &frame : frames) {
        const QVector<float> tensor = screenClipTensor(frame, 224);
        QCOMPARE(tensor.size(), 3 * 224 * 224);
        for (int channel = 0; channel < 3; ++channel) {
            // The band edges resample against the blue either side, so the
            // centre of the crop is what is asserted, not its corners.
            const int middle = channel * 224 * 224 + 112 * 224 + 112;
            QVERIFY2(std::abs(tensor.at(middle) - red[channel]) < 0.01f,
                     qPrintable(QStringLiteral("channel %1 got %2 want %3")
                                    .arg(channel)
                                    .arg(double(tensor.at(middle)))
                                    .arg(double(red[channel]))));
        }
    }
}

void TstScreenPrompts::theShippedPreprocessingAgreesWithTheRecordingPipeline()
{
    // The seam nothing measured. There are two CLIP preprocessors in this
    // repository and only one of them ships: make-screen-fixtures.py resizes
    // with PIL's bicubic filter and recorded the embeddings every threshold
    // above is calibrated against, and screenClipTensor resizes with Qt's
    // SmoothTransformation and is what runs on a device. If those two ever
    // stop seeing the same pixels, the calibration proved by the assertions
    // above stops applying to the thing that ships, and nothing else in the
    // gate would say so.
    //
    // passport_crop_224.png is the 224x224 crop the Python side fed the model,
    // written by the same script beside the embeddings. Running it back through
    // screenClipTensor is the identity - a 224x224 image scales and crops to
    // itself - so what is compared is one resampler against the other over the
    // same photograph, in the model's own units.
    //
    // The bounds are the measured divergence with headroom, not a guess. Round
    // one of the I-3 review put both crops through the real int8 encoder:
    // the Python crop scores Document +0.0848 and the Qt crop +0.0821, against
    // a threshold of 0.045. Pixel divergence was 1.35/255 mean and 29/255 peak,
    // which is 0.020 and 0.43 in these normalized units.
    const QVector<float> shipped =
        screenClipTensor(readAll(fixturePath(QStringLiteral("passport_specimen.jpg"))), 224);
    const QVector<float> recorded =
        screenClipTensor(readAll(fixturePath(QStringLiteral("passport_crop_224.png"))), 224);
    QCOMPARE(shipped.size(), 3 * 224 * 224);
    QCOMPARE(recorded.size(), shipped.size());

    double total = 0.0;
    double peak = 0.0;
    for (int i = 0; i < shipped.size(); ++i) {
        const double delta = std::abs(double(shipped.at(i)) - double(recorded.at(i)));
        total += delta;
        peak = std::max(peak, delta);
    }
    const double mean = total / double(shipped.size());
    QVERIFY2(mean < 0.05, qPrintable(QStringLiteral("mean %1").arg(mean)));
    QVERIFY2(peak < 1.0, qPrintable(QStringLiteral("peak %1").arg(peak)));
}

void TstScreenPrompts::theRecordedEmbeddingsNameTheTableTheyWereRecordedBeside()
{
    // Every acceptance assertion in this file reads a recording rather than a
    // model, so the recording has to name what it was recorded from. Without
    // this, regenerating screen_prompts.json against different weights and
    // forgetting to re-run make-screen-fixtures.py leaves the gate asserting a
    // new table against the old model's answers, and passing.
    const auto table = ScreenPrompts::parse(shippedTable());
    QVERIFY(table.has_value());
    const QJsonObject recording =
        QJsonDocument::fromJson(readAll(fixturePath(QStringLiteral("screen_embeddings.json"))))
            .object();
    QCOMPARE(recording.value(QStringLiteral("model_sha256")).toString(), table->modelSha256());
    QCOMPARE(recording.value(QStringLiteral("prompts_version")).toString(),
             table->promptsVersion());
}

void TstScreenPrompts::normalizeMakesAUnitVector()
{
    QVector<float> vec{3.0f, 4.0f};
    QVERIFY(screenL2Normalize(vec));
    QVERIFY(std::abs(vec.at(0) - 0.6f) < 1e-5f);
    QVERIFY(std::abs(vec.at(1) - 0.8f) < 1e-5f);
}

void TstScreenPrompts::normalizeRefusesAVectorWithNoMagnitude()
{
    QVector<float> vec(512, 0.0f);
    QVERIFY(!screenL2Normalize(vec));
}

void TstScreenPrompts::normalizeRefusesANonFiniteVector()
{
    QVector<float> vec{1.0f, std::numeric_limits<float>::quiet_NaN()};
    QVERIFY(!screenL2Normalize(vec));
}

void TstScreenPrompts::normalizeRefusesAnEmptyVector()
{
    QVector<float> vec;
    QVERIFY(!screenL2Normalize(vec));
}

QTEST_MAIN(TstScreenPrompts)
#include "tst_screen_prompts.moc"
