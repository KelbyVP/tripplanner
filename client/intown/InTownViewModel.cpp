#include "InTownViewModel.h"
#include "AppPaths.h"
#include "QmlSingleton.h"

#include <QCoreApplication>
#include <QDir>

// Qt's Q_INIT_RESOURCE declares inside the calling namespace; these callers sit in an anonymous one.
int qInitResources_intownpack();

namespace {

QString formatHoursMinutes(int totalMin)
{
    if (totalMin <= 0)
        return QStringLiteral("0 m");
    const int h = totalMin / 60;
    const int m = totalMin % 60;
    if (h > 0 && m > 0)
        return QStringLiteral("%1 h %2 m").arg(h).arg(m);
    if (h > 0)
        return QStringLiteral("%1 h").arg(h);
    return QStringLiteral("%1 m").arg(m);
}

} // namespace

InTownViewModel *InTownViewModel::s_instance = nullptr;

InTownViewModel::InTownViewModel(const QString &profileStorageDir, QObject *parent)
    : QObject(parent)
    , m_taste(profileStorageDir)
    , m_packPath(QStringLiteral(TP_INTOWN_PACK_DEFAULT))
    , m_interview(*this)
    , m_shortlist(*this)
{
    if (!profileStorageDir.isEmpty()) {
        m_votes.setStoragePath(QDir(profileStorageDir).filePath(QStringLiteral("intown_votes.json")),
                               m_travelerId);
    }
    s_instance = this;
}

InTownViewModel::~InTownViewModel()
{
    if (s_instance == this)
        s_instance = nullptr;
}

InTownViewModel *InTownViewModel::instance()
{
    if (!s_instance) {
        s_instance = new InTownViewModel(AppPaths::appData());
        s_instance->setAllowGenericFallback(
            QCoreApplication::applicationName() == QLatin1String("Are We There Yet"));
        s_instance->setCurrentTraveler(QStringLiteral("traveler_local"));
    }
    return s_instance;
}

InTownViewModel *InTownViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<InTownViewModel>(engine, [] { return InTownViewModel::instance(); });
}

void InTownViewModel::setPlaceName(const QString &name)
{
    if (m_placeName == name)
        return;
    m_placeName = name;
    emit placeNameChanged();
}

void InTownViewModel::setAshore(const QString &numeral, const QString &unit)
{
    if (m_ashoreNumeral == numeral && m_ashoreUnit == unit)
        return;
    m_ashoreNumeral = numeral;
    m_ashoreUnit = unit;
    emit ashoreNumeralChanged();
    emit ashoreUnitChanged();
}

void InTownViewModel::setIsEmpty(bool empty)
{
    if (m_isEmpty == empty)
        return;
    m_isEmpty = empty;
    emit isEmptyChanged();
}

void InTownViewModel::applyLookLock(const QString &skin)
{
    m_isLookLocked = true;
    m_currentSkin = skin.isEmpty() ? QStringLiteral("ocean") : skin;
    setPlaceName(QStringLiteral("Halifax"));
    setAshore(QStringLiteral("7 h 41 m"), QStringLiteral("ashore"));
    setIsEmpty(false);
    emit lookLockedChanged();
    emit currentSkinChanged();
    emit stateChanged();
}

void InTownViewModel::clearLookLock()
{
    m_isLookLocked = false;
    setPlaceName(QString());
    setAshore(QString(), QString());
    setIsEmpty(true);
    emit lookLockedChanged();
    emit stateChanged();
}

void InTownViewModel::refresh()
{
    emit stateChanged();
}

void InTownViewModel::ensurePackLoaded()
{
    if (!m_packLoaded) {
        ::qInitResources_intownpack();
        m_pack = InTownPack::load(m_packPath);
        m_packLoaded = true;
    }
}

void InTownViewModel::setPackPath(const QString &path)
{
    m_packPath = path;
    m_packLoaded = false;
}

void InTownViewModel::setTravelerRoster(const QStringList &roster)
{
    m_roster = roster;
    refresh();
}

void InTownViewModel::setCurrentTraveler(const QString &travelerId)
{
    const QString clean = travelerId.trimmed();
    m_travelerId = clean.isEmpty() ? QStringLiteral("traveler_local") : clean;
    m_votes.switchTraveler(m_travelerId);
    refresh();
}

void InTownViewModel::setShoreDeductions(int tenderOutMin, int tenderBackMin,
                                         int queueMin, int transitEachWayMin, int bufferMin)
{
    m_tenderOutMin = qMax(0, tenderOutMin);
    m_tenderBackMin = qMax(0, tenderBackMin);
    m_queueMin = qMax(0, queueMin);
    m_transitEachWayMin = qMax(0, transitEachWayMin);
    m_bufferMin = qMax(0, bufferMin);
    refresh();
}

void InTownViewModel::toggleBreakdown()
{
    m_breakdownOpen = !m_breakdownOpen;
    emit breakdownOpenChanged();
}

void InTownViewModel::recordTravelerTopVote(const QString &travelerId, const QString &optionId)
{
    m_votes.setTravelerTopPick(travelerId, optionId);
    refresh();
}

const InTownPlace *InTownViewModel::activePlace() const
{
    if (!m_placeOpen)
        return nullptr;
    if (const InTownPlace *found = m_pack.findPlace(m_placeName, m_country))
        return found;
    if (m_usingFallbackPlace && m_fallbackPlace.placeName == m_placeName)
        return &m_fallbackPlace;
    return nullptr;
}

int InTownViewModel::effectiveAshoreMinutes() const
{
    if (!m_placeOpen || m_deadlineMin <= m_earliestStartMin || m_earliestStartMin < 0)
        return 0;
    const int gross = m_deadlineMin - m_earliestStartMin;
    const int deductions = m_tenderOutMin + m_tenderBackMin + m_queueMin
        + (m_transitEachWayMin * 2) + m_bufferMin;
    return qMax(0, gross - deductions);
}

QString InTownViewModel::effectiveAshoreLine() const
{
    const int mins = effectiveAshoreMinutes();
    if (mins <= 0)
        return QString();
    return formatHoursMinutes(mins) + QStringLiteral(" effective ashore");
}

QString InTownViewModel::ashoreBreakdownLine() const
{
    if (!m_placeOpen || m_deadlineMin <= m_earliestStartMin || m_earliestStartMin < 0)
        return QString();
    const int gross = m_deadlineMin - m_earliestStartMin;
    const QChar minus(0x2212);
    QStringList parts;
    parts.append(formatHoursMinutes(gross) + QStringLiteral(" window"));
    const int tenderTotal = m_tenderOutMin + m_tenderBackMin;
    if (tenderTotal > 0)
        parts.append(QStringLiteral("%1 %2 tender").arg(minus).arg(formatHoursMinutes(tenderTotal)));
    if (m_queueMin > 0)
        parts.append(QStringLiteral("%1 %2 queue").arg(minus).arg(formatHoursMinutes(m_queueMin)));
    if (m_transitEachWayMin > 0)
        parts.append(QStringLiteral("%1 %2 transit")
                         .arg(minus)
                         .arg(formatHoursMinutes(m_transitEachWayMin * 2)));
    if (m_bufferMin > 0)
        parts.append(QStringLiteral("%1 %2 buffer").arg(minus).arg(formatHoursMinutes(m_bufferMin)));
    return parts.join(QStringLiteral(" "));
}

QString InTownViewModel::partySplitLine() const
{
    const InTownPlace *place = activePlace();
    if (!place || place->options.isEmpty())
        return QString();

    QStringList party = m_roster;
    if (!m_travelerId.isEmpty() && !party.contains(m_travelerId))
        party.prepend(m_travelerId);
    if (party.size() < 2)
        return QString();

    auto titleOf = [place](const QString &optId) -> QString {
        for (const InTownOption &o : place->options) {
            if (o.id == optId)
                return o.title;
        }
        return QString();
    };

    QVector<QPair<QString, QString>> topPicks;
    QString firstChoiceId;
    bool diverged = false;

    for (const QString &member : party) {
        QString bestId;
        const QHash<QString, InTownVoteMark> marks = m_votes.marksForTraveler(member);
        for (auto it = marks.constBegin(); it != marks.constEnd(); ++it) {
            if (it.value().mark == QLatin1String("up") && it.value().rank == 1) {
                if (!titleOf(it.key()).isEmpty()) {
                    bestId = it.key();
                    break;
                }
            }
        }
        if (bestId.isEmpty() && m_taste.hasProfile(member)) {
            const TasteProfile prof = m_taste.loadProfile(member);
            if (!prof.splitOk && member == m_travelerId)
                return QString();
            for (const QString &interest : prof.interestTags) {
                for (const InTownOption &opt : place->options) {
                    if (opt.tags.contains(interest) && !prof.hasHardConflict(opt.tags)) {
                        bestId = opt.id;
                        break;
                    }
                }
                if (!bestId.isEmpty())
                    break;
            }
        }
        if (bestId.isEmpty())
            continue;
        if (firstChoiceId.isEmpty())
            firstChoiceId = bestId;
        else if (bestId != firstChoiceId)
            diverged = true;
        topPicks.append({member, titleOf(bestId)});
    }

    if (!diverged || topPicks.size() < 2)
        return QString();

    QStringList pairings;
    for (const auto &pair : topPicks)
        pairings.append(QStringLiteral("%1: %2").arg(pair.first, pair.second));
    return QStringLiteral("Party split option · ") + pairings.join(QStringLiteral(" · "));
}

void InTownViewModel::setOffline(bool offline)
{
    m_offline = offline;
    refresh();
}

bool InTownViewModel::hasProfile() const
{
    return m_taste.hasProfile(m_travelerId);
}

QString InTownViewModel::statusLine() const
{
    // K25. No window: the locked empty copy. A window with no profile starts
    // the interview. Options ready: this traveler's picks, plus who is still
    // outstanding, and the offline note when last-good is what is painted.
    if (!m_placeOpen)
        return emptyLine();
    if (!hasProfile())
        return QStringLiteral("Tell us about you.");

    QString line = QStringLiteral("Your picks.");
    QStringList others = m_roster;
    others.removeAll(m_travelerId);
    if (!others.isEmpty())
        line += QStringLiteral(" Waiting on %1.").arg(others.join(QStringLiteral(", ")));
    if (m_offline)
        line += QStringLiteral(" %1.").arg(offlineNote());
    return line;
}


QString InTownViewModel::interviewPrompt() const { return m_interview.prompt(); }
QString InTownViewModel::interviewType() const { return m_interview.type(); }
QVariantList InTownViewModel::interviewChips() const { return m_interview.chips(); }
QStringList InTownViewModel::interviewOptionLabels() const { return m_interview.optionLabels(); }
QString InTownViewModel::progressLine() const { return m_interview.progressLine(); }
int InTownViewModel::interviewNumberValue() const { return m_interview.numberValue(); }

void InTownViewModel::beginInterview() { m_interview.begin(); }
void InTownViewModel::toggleInterviewChip(const QString &label) { m_interview.toggleChip(label); }
void InTownViewModel::setInterviewChoice(const QString &label) { m_interview.setChoice(label); }
void InTownViewModel::setInterviewNumber(int minutes) { m_interview.setNumber(minutes); }
void InTownViewModel::setInterviewText(const QString &text) { m_interview.setText(text); }
void InTownViewModel::nextInterviewQuestion() { m_interview.next(); }
void InTownViewModel::backInterviewQuestion() { m_interview.back(); }
void InTownViewModel::finishInterview() { m_interview.finish(); }
void InTownViewModel::retakeInterview() { m_interview.begin(); }

QString InTownViewModel::placeHeading() const { return m_shortlist.placeHeading(); }
QString InTownViewModel::heroLine() const { return m_shortlist.heroLine(); }
QVariantList InTownViewModel::cards() const { return m_shortlist.cards(); }

bool InTownViewModel::cardFits(const InTownOption &option, double townLat, double townLon,
                               int deadlineMin, int earliestStartMin, bool stayDay)
{
    return inTownCardFits(option, townLat, townLon, deadlineMin, earliestStartMin, stayDay);
}

void InTownViewModel::openPlace(const QString &placeName, const QString &country,
                                int deadlineMin, int earliestStartMin)
{
    m_shortlist.openPlace(placeName, country, deadlineMin, earliestStartMin);
}

void InTownViewModel::tapCard(const QString &optionId) { m_shortlist.tapCard(optionId); }
void InTownViewModel::cantCard(const QString &optionId) { m_shortlist.cantCard(optionId); }
void InTownViewModel::skipCard(const QString &optionId) { m_shortlist.skipCard(optionId); }
int InTownViewModel::rankFor(const QString &optionId) const { return m_shortlist.rankFor(optionId); }
QString InTownViewModel::markFor(const QString &optionId) const { return m_shortlist.markFor(optionId); }
