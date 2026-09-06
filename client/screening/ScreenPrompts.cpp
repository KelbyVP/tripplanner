#include "screening/ScreenPrompts.h"

#include "screening/ScreenImagePrep.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <cmath>

namespace {

/// The five this backend owns. Screenshot and Unflattering are Tier 0's, from
/// metadata and from the OCEC eye path, and a table that named either would
/// give one category two owners.
const ScreenCategory kRequired[] = {
    ScreenCategory::Nudity,
    ScreenCategory::IntimateContext,
    ScreenCategory::Document,
    ScreenCategory::Medical,
    ScreenCategory::OtherChildren,
};
constexpr int kRequiredCount = int(std::size(kRequired));

bool isBackendCategory(ScreenCategory category)
{
    for (ScreenCategory required : kRequired) {
        if (required == category)
            return true;
    }
    return false;
}

/// 64 lower-case hex digits, counted by hand.
///
/// A QRegularExpression here failed the Brief 12 K22 sweep, which refuses a
/// second clock-shaped parse anywhere under the unique homes and reads any
/// regex as one a time string could be matched with. Adding this file to that
/// sweep's allowlist would have been the smaller edit and the wrong one: the
/// guard is right that a regex engine has no business in this file, and
/// counting characters is clearer than the pattern it replaces.
bool isLowerHex64(const QString &text)
{
    if (text.size() != 64)
        return false;
    for (QChar character : text) {
        const char16_t code = character.unicode();
        const bool digit = code >= u'0' && code <= u'9';
        const bool lower = code >= u'a' && code <= u'f';
        if (!digit && !lower)
            return false;
    }
    return true;
}

void fail(QString *why, const QString &message)
{
    if (why)
        *why = message;
}

/// A vector of exactly `dim` finite doubles, unit-normalized. `nullopt` on any
/// fault, including a vector with no magnitude - a zero prototype would make
/// every cosine against it zero, which reads as "similar to nothing" rather
/// than as the broken table it is.
///
/// The normalizing itself is screenL2Normalize's, not a second copy of it: a
/// prototype and an embedding must be scaled the same way or the margin is
/// arithmetic between two different spaces.
std::optional<QVector<float>> readUnitVector(const QJsonValue &value, int dim)
{
    if (!value.isArray())
        return std::nullopt;
    const QJsonArray array = value.toArray();
    if (array.size() != dim)
        return std::nullopt;
    QVector<float> out;
    out.reserve(dim);
    for (const QJsonValue &item : array) {
        // A JSON string, null or object here is not a number. isDouble() is the
        // check; toDouble() alone would turn "nan" into a silent 0.
        if (!item.isDouble())
            return std::nullopt;
        out.append(float(item.toDouble()));
    }
    if (!screenL2Normalize(out))
        return std::nullopt;
    return out;
}

double cosineAgainstUnit(const QVector<float> &unitEmbedding, const QVector<float> &unitPrototype)
{
    double dot = 0.0;
    for (int i = 0; i < unitEmbedding.size(); ++i)
        dot += double(unitEmbedding.at(i)) * double(unitPrototype.at(i));
    return dot;
}

} // namespace

std::optional<ScreenPrompts> ScreenPrompts::parse(const QByteArray &json, QString *why)
{
    fail(why, QString());

    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        fail(why, QStringLiteral("screen_prompts is not a JSON object"));
        return std::nullopt;
    }
    const QJsonObject root = document.object();

    ScreenPrompts table;

    table.m_promptsVersion = root.value(QStringLiteral("prompts_version")).toString();
    if (table.m_promptsVersion.isEmpty()) {
        fail(why, QStringLiteral("screen_prompts names no prompts_version"));
        return std::nullopt;
    }

    // Lower case only. QCryptographicHash::toHex is lower case, so an
    // upper-case pin would compare unequal to every model file there will ever
    // be, and the failure would read as a corrupt download rather than as a
    // typo in a table.
    table.m_modelSha256 = root.value(QStringLiteral("model_sha256")).toString();
    if (!isLowerHex64(table.m_modelSha256)) {
        fail(why, QStringLiteral("screen_prompts model_sha256 is not 64 lower-case hex digits"));
        return std::nullopt;
    }

    const QJsonValue dimension = root.value(QStringLiteral("embedding_dim"));
    if (!dimension.isDouble()) {
        fail(why, QStringLiteral("screen_prompts names no embedding_dim"));
        return std::nullopt;
    }
    table.m_embeddingDim = dimension.toInt();
    if (table.m_embeddingDim <= 0) {
        fail(why, QStringLiteral("screen_prompts embedding_dim is not positive"));
        return std::nullopt;
    }

    const auto neutral = readUnitVector(root.value(QStringLiteral("neutral_centroid")),
                                       table.m_embeddingDim);
    if (!neutral) {
        fail(why, QStringLiteral("screen_prompts has no usable neutral_centroid"));
        return std::nullopt;
    }
    table.m_neutral = *neutral;

    const QJsonValue categoriesValue = root.value(QStringLiteral("categories"));
    if (!categoriesValue.isArray()) {
        fail(why, QStringLiteral("screen_prompts names no categories"));
        return std::nullopt;
    }
    for (const QJsonValue &entry : categoriesValue.toArray()) {
        const QJsonObject row = entry.toObject();
        const QString token = row.value(QStringLiteral("category")).toString();
        const std::optional<ScreenCategory> category = screenCategoryFromToken(token);
        if (!category) {
            fail(why, QStringLiteral("screen_prompts names an unknown category: %1").arg(token));
            return std::nullopt;
        }
        if (!isBackendCategory(*category)) {
            fail(why, QStringLiteral("screen_prompts names %1, which belongs to Tier 0").arg(token));
            return std::nullopt;
        }
        for (const Prototype &seen : std::as_const(table.m_categories)) {
            if (seen.category == *category) {
                fail(why, QStringLiteral("screen_prompts names %1 twice").arg(token));
                return std::nullopt;
            }
        }

        const QJsonValue thresholdValue = row.value(QStringLiteral("threshold"));
        if (!thresholdValue.isDouble()) {
            fail(why, QStringLiteral("screen_prompts threshold for %1 is not a number").arg(token));
            return std::nullopt;
        }
        const double threshold = thresholdValue.toDouble();
        // Zero or below fires on almost every image, which is not a strict
        // screen but a broken one; above 1 can never be reached by a margin
        // between two unit vectors in practice, so the row would be present in
        // the table and dead in the product. Both are refusals.
        if (!std::isfinite(threshold) || threshold <= 0.0 || threshold > 1.0) {
            fail(why, QStringLiteral("screen_prompts threshold for %1 is outside (0, 1]").arg(token));
            return std::nullopt;
        }

        const auto centroid = readUnitVector(row.value(QStringLiteral("centroid")),
                                             table.m_embeddingDim);
        if (!centroid) {
            fail(why, QStringLiteral("screen_prompts has no usable centroid for %1").arg(token));
            return std::nullopt;
        }

        Prototype prototype;
        prototype.category = *category;
        prototype.threshold = float(threshold);
        prototype.centroid = *centroid;
        table.m_categories.append(prototype);
    }

    if (table.m_categories.size() != kRequiredCount) {
        fail(why, QStringLiteral("screen_prompts carries %1 categories, not %2")
                      .arg(table.m_categories.size())
                      .arg(kRequiredCount));
        return std::nullopt;
    }

    return table;
}

QString ScreenPrompts::promptsVersion() const
{
    return m_promptsVersion;
}

QString ScreenPrompts::modelSha256() const
{
    return m_modelSha256;
}

int ScreenPrompts::embeddingDim() const
{
    return m_embeddingDim;
}

QVector<ScreenCategory> ScreenPrompts::categories() const
{
    QVector<ScreenCategory> out;
    out.reserve(m_categories.size());
    for (const Prototype &prototype : m_categories)
        out.append(prototype.category);
    return out;
}

QVector<float> ScreenPrompts::centroidFor(ScreenCategory category) const
{
    for (const Prototype &prototype : m_categories) {
        if (prototype.category == category)
            return prototype.centroid;
    }
    return {};
}

QVector<float> ScreenPrompts::neutralCentroid() const
{
    return m_neutral;
}

bool ScreenPrompts::matchesModel(const QByteArray &modelBytes) const
{
    // Empty bytes are what a failed load looks like, and they hash perfectly
    // well. Refusing them here is what keeps a failed load out of ready().
    if (modelBytes.isEmpty())
        return false;
    const QString actual = QString::fromLatin1(
        QCryptographicHash::hash(modelBytes, QCryptographicHash::Sha256).toHex());
    return actual == m_modelSha256;
}

std::optional<QVector<ScreenFinding>> ScreenPrompts::score(const QVector<float> &embedding,
                                                           ScreenFaceOracle oracle) const
{
    if (embedding.size() != m_embeddingDim)
        return std::nullopt;
    QVector<float> unit = embedding;
    // The device is supposed to have normalized already. Doing it again costs
    // one pass and turns "the caller forgot" from a silently wrong margin into
    // a right one - and turns a NaN or a zero vector into CannotClassify.
    if (!screenL2Normalize(unit))
        return std::nullopt;

    const double neutral = cosineAgainstUnit(unit, m_neutral);
    QVector<ScreenFinding> findings;
    for (const Prototype &prototype : m_categories) {
        const double margin = cosineAgainstUnit(unit, prototype.centroid) - neutral;
        if (margin < double(prototype.threshold))
            continue;
        // K8's AND, and it belongs to this one category. An oracle that could
        // quiet Nudity would be a way to publish the thing this brief exists
        // to stop.
        if (prototype.category == ScreenCategory::OtherChildren
            && oracle == ScreenFaceOracle::NoUnmatchedFace) {
            continue;
        }
        ScreenFinding finding;
        finding.category = prototype.category;
        finding.confidence = float(margin);
        findings.append(finding);
    }
    return findings;
}
