#include "InTownShortlistVM.h"

#include "InTownViewModel.h"

#include "InTownFit.h"

#include <QHash>
#include <QVariantMap>

InTownShortlistVM::InTownShortlistVM(InTownViewModel &owner)
    : m_owner(owner)
{
}

QString InTownShortlistVM::placeHeading() const
{
    if (!m_owner.m_placeOpen)
        return QString();
    return m_owner.m_placeName + QStringLiteral(", ") + m_owner.m_country;
}

QString InTownShortlistVM::heroLine() const
{
    if (m_owner.m_ashoreNumeral.isEmpty())
        return QString();
    return m_owner.m_ashoreNumeral + QStringLiteral(" ") + m_owner.m_ashoreUnit;
}

QVariantList InTownShortlistVM::cards() const
{
    QVariantList out;
    if (!m_owner.m_placeOpen)
        return out;
    const InTownPlace *place = m_owner.activePlace();
    if (!place)
        return out;

    for (const InTownOption &option : place->options) {
        QVariantMap card;
        card[QStringLiteral("optionId")] = option.id;
        card[QStringLiteral("name")] = option.title;
        card[QStringLiteral("glyph")] = option.kind == QLatin1String("dining")
                                            ? QStringLiteral("D")
                                            : QStringLiteral("A");
        card[QStringLiteral("durationLine")] = QStringLiteral("%1 min").arg(option.durationMin);
        if (option.costAmount > 0.0)
            card[QStringLiteral("costLine")] =
                QStringLiteral("%1 %2").arg(QString::number(option.costAmount), option.costCurrency);
        else
            card[QStringLiteral("costLine")] = QStringLiteral("Free");

        const bool fits = inTownCardFits(option, place->townLat, place->townLon, m_owner.m_deadlineMin,
                                         m_owner.m_earliestStartMin, false);
        card[QStringLiteral("fitLine")] =
            m_owner.m_deadlineMin > 0 ? (fits ? QStringLiteral("Fits") : QStringLiteral("Too far")) : QString();

        const int rank = m_owner.m_votes.getRankForOption(option.id);
        card[QStringLiteral("rank")] = rank;
        const QString mark = m_owner.m_votes.getMarkTypeForOption(option.id);
        card[QStringLiteral("mark")] = mark == QLatin1String("unmarked") ? QString() : mark;
        card[QStringLiteral("greyed")] = mark == QLatin1String("cant") || (m_owner.m_deadlineMin > 0 && !fits);
        out.append(card);
    }
    return out;
}

void InTownShortlistVM::openPlace(const QString &placeName, const QString &country,
                                  int deadlineMin, int earliestStartMin)
{
    m_owner.ensurePackLoaded();
    m_owner.m_usingFallbackPlace = false;
    const InTownPlace *place = m_owner.m_pack.findPlace(placeName, country);
    if (!place && m_owner.m_allowGenericFallback && !placeName.trimmed().isEmpty()) {
        m_owner.m_fallbackPlace = InTownPack::buildGenericFallbackPlace(placeName, country);
        m_owner.m_usingFallbackPlace = true;
        place = &m_owner.m_fallbackPlace;
    }
    if (!place) {
        // K15: a miss never invents when fallback is disabled.
        m_owner.m_placeOpen = false;
        if (!m_owner.m_isLookLocked)
            m_owner.setIsEmpty(true);
        m_owner.refresh();
        return;
    }

    m_owner.m_placeOpen = true;
    m_owner.m_country = country.trimmed().isEmpty() ? place->country : country;
    m_owner.m_deadlineMin = deadlineMin;
    m_owner.m_earliestStartMin = earliestStartMin;
    m_owner.setPlaceName(placeName);
    m_owner.setIsEmpty(false);

    // K41: on shortlist paint, this device projects its local T4 hard_* tags
    // onto the candidate cards as T2 cant marks, before any tap.
    if (m_owner.hasProfile()) {
        QHash<QString, QStringList> cardTags;
        for (const InTownOption &option : place->options)
            cardTags.insert(option.id, option.tags);
        m_owner.m_votes.projectHardConstraints(m_owner.m_travelerId, cardTags, m_owner.m_taste);
    }
    m_owner.refresh();
}

void InTownShortlistVM::tapCard(const QString &optionId)
{
    m_owner.m_votes.cycleRank(optionId);
    m_owner.refresh();
}

void InTownShortlistVM::cantCard(const QString &optionId)
{
    m_owner.m_votes.setMark(optionId, QStringLiteral("cant"));
    m_owner.refresh();
}

void InTownShortlistVM::skipCard(const QString &optionId)
{
    m_owner.m_votes.setMark(optionId, QStringLiteral("skip"));
    m_owner.refresh();
}

int InTownShortlistVM::rankFor(const QString &optionId) const
{
    return m_owner.m_votes.getRankForOption(optionId);
}

QString InTownShortlistVM::markFor(const QString &optionId) const
{
    const QString mark = m_owner.m_votes.getMarkTypeForOption(optionId);
    return mark == QLatin1String("unmarked") ? QString() : mark;
}
