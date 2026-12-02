#include "InTownViewModel.h"
#include "ui/QmlSingleton.h"

#include <algorithm>
#include <cmath>

InTownViewModel *InTownViewModel::s_instance = nullptr;

InTownViewModel::InTownViewModel(const QString &profileStorageDir, QObject *parent)
    : QObject(parent)
    , m_taste(profileStorageDir)
    , m_packPath(QStringLiteral(TP_INTOWN_PACK_DEFAULT))
{
    s_instance = this;
}

InTownViewModel::~InTownViewModel()
{
    if (s_instance == this)
        s_instance = nullptr;
}

InTownViewModel *InTownViewModel::instance()
{
    if (!s_instance)
        s_instance = new InTownViewModel();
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
        Q_INIT_RESOURCE(intownpack);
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
    m_travelerId = travelerId;
    refresh();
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

QString InTownViewModel::interviewPrompt() const
{
    return m_session.currentQuestion().prompt;
}

QString InTownViewModel::interviewType() const
{
    return m_session.currentQuestion().type;
}

QVariantList InTownViewModel::interviewChips() const
{
    QVariantList chips;
    const InterviewQuestion q = m_session.currentQuestion();
    const QJsonArray chosen = m_session.answersJson().value(QString::number(q.id)).toArray();
    for (const QString &label : q.chips) {
        QVariantMap chip;
        chip[QStringLiteral("label")] = label;
        chip[QStringLiteral("selected")] = QJsonArray(chosen).contains(label);
        chip[QStringLiteral("badge")] = QString();
        chips.append(chip);
    }
    if (q.type == QLatin1String("rank")) {
        // Q2 ranks the already-chosen interests; the badge is the tap order.
        const QJsonArray ranked = m_session.answersJson().value(QString::number(q.id)).toArray();
        chips.clear();
        for (int i = 0; i < ranked.size(); ++i) {
            QVariantMap chip;
            chip[QStringLiteral("label")] = ranked.at(i).toString();
            chip[QStringLiteral("selected")] = true;
            chip[QStringLiteral("badge")] = QString::number(i + 1);
            chips.append(chip);
        }
    }
    return chips;
}

QStringList InTownViewModel::interviewOptionLabels() const
{
    return m_session.currentQuestion().optionLabels;
}

QString InTownViewModel::progressLine() const
{
    return m_session.progressLine();
}

QString InTownViewModel::placeHeading() const
{
    if (!m_placeOpen)
        return QString();
    return m_placeName + QStringLiteral(", ") + m_country;
}

QString InTownViewModel::heroLine() const
{
    if (m_ashoreNumeral.isEmpty())
        return QString();
    return m_ashoreNumeral + QStringLiteral(" ") + m_ashoreUnit;
}

bool InTownViewModel::cardFits(const InTownOption &option, double townLat, double townLon,
                               int deadlineMin, int earliestStartMin, bool stayDay)
{
    // K19: budgeted duration max(catalog + 20, catalog x 1.2), return travel
    // from the option's coords, buffer 15, planning margin 20/30. Kit owns the
    // physics; this is only the wiring. No Leave-by call anywhere (K19).
    if (deadlineMin <= 0)
        return false;
    const int budget = std::max(option.durationMin + 20,
                                static_cast<int>(std::ceil(option.durationMin * 1.2)));
    InTownFitInput in;
    in.deadlineMin = deadlineMin;
    in.planningMarginMin = stayDay ? 30 : 20;
    in.bufferMin = 15;
    in.lastEndMin = earliestStartMin + budget;
    in.fromLat = option.lat;
    in.fromLon = option.lon;
    in.originLat = townLat;
    in.originLon = townLon;
    return inTownFitsDeadline(in).fits;
}

QVariantList InTownViewModel::cards() const
{
    QVariantList out;
    if (!m_placeOpen)
        return out;
    const InTownPlace *place = m_pack.findPlace(m_placeName, m_country);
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

        const bool fits = cardFits(option, place->townLat, place->townLon, m_deadlineMin,
                                   m_earliestStartMin, false);
        card[QStringLiteral("fitLine")] =
            m_deadlineMin > 0 ? (fits ? QStringLiteral("Fits") : QStringLiteral("Too far")) : QString();

        const int rank = m_votes.getRankForOption(option.id);
        card[QStringLiteral("rank")] = rank;
        const QString mark = m_votes.getMarkTypeForOption(option.id);
        card[QStringLiteral("mark")] = mark == QLatin1String("unmarked") ? QString() : mark;
        card[QStringLiteral("greyed")] = mark == QLatin1String("cant") || (m_deadlineMin > 0 && !fits);
        out.append(card);
    }
    return out;
}

void InTownViewModel::openPlace(const QString &placeName, const QString &country,
                                int deadlineMin, int earliestStartMin)
{
    ensurePackLoaded();
    const InTownPlace *place = m_pack.findPlace(placeName, country);
    if (!place) {
        // K15: a miss never invents. The plate stays empty unless the
        // look-lock holds a window of its own.
        m_placeOpen = false;
        if (!m_isLookLocked)
            setIsEmpty(true);
        refresh();
        return;
    }

    m_placeOpen = true;
    m_country = country;
    m_deadlineMin = deadlineMin;
    m_earliestStartMin = earliestStartMin;
    setPlaceName(placeName);
    setIsEmpty(false);

    // K41: on shortlist paint, this device projects its local T4 hard_* tags
    // onto the candidate cards as T2 cant marks, before any tap.
    if (hasProfile()) {
        QHash<QString, QStringList> cardTags;
        for (const InTownOption &option : place->options)
            cardTags.insert(option.id, option.tags);
        m_votes.projectHardConstraints(m_travelerId, cardTags, m_taste);
    }
    refresh();
}

void InTownViewModel::beginInterview()
{
    ensurePackLoaded();
    m_session.reset(m_pack.interview, m_travelerId);
    refresh();
}

void InTownViewModel::toggleInterviewChip(const QString &label)
{
    m_session.toggleChip(label);
    refresh();
}

void InTownViewModel::setInterviewChoice(const QString &label)
{
    m_session.setChoice(label);
    refresh();
}

void InTownViewModel::setInterviewNumber(int minutes)
{
    m_session.setNumber(minutes);
    refresh();
}

void InTownViewModel::setInterviewText(const QString &text)
{
    m_session.setText(text);
    refresh();
}

void InTownViewModel::nextInterviewQuestion()
{
    m_session.advance();
    refresh();
}

void InTownViewModel::backInterviewQuestion()
{
    m_session.retreat();
    refresh();
}

int InTownViewModel::interviewNumberValue() const
{
    return m_session.numberValueOrDefault();
}

void InTownViewModel::finishInterview()
{
    if (!m_session.isActive())
        return;
    // K3/K4: the profile lands on the traveler's personal T4 row through the
    // JsonFileStore session. Nothing trip-scope is written here.
    m_taste.saveProfile(m_session.buildProfile());
    m_session = InTownInterviewSession();
    refresh();
}

void InTownViewModel::retakeInterview()
{
    // K3: retake is a control, not a per-place quiz.
    beginInterview();
}

void InTownViewModel::tapCard(const QString &optionId)
{
    m_votes.cycleRank(optionId);
    refresh();
}

void InTownViewModel::cantCard(const QString &optionId)
{
    m_votes.setMark(optionId, QStringLiteral("cant"));
    refresh();
}

void InTownViewModel::skipCard(const QString &optionId)
{
    m_votes.setMark(optionId, QStringLiteral("skip"));
    refresh();
}

int InTownViewModel::rankFor(const QString &optionId) const
{
    return m_votes.getRankForOption(optionId);
}

QString InTownViewModel::markFor(const QString &optionId) const
{
    const QString mark = m_votes.getMarkTypeForOption(optionId);
    return mark == QLatin1String("unmarked") ? QString() : mark;
}
