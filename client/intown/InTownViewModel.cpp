#include "InTownViewModel.h"
#include "QmlSingleton.h"

// Qt's Q_INIT_RESOURCE declares inside the calling namespace; these callers sit in an anonymous one.
int qInitResources_intownpack();

InTownViewModel *InTownViewModel::s_instance = nullptr;

InTownViewModel::InTownViewModel(const QString &profileStorageDir, QObject *parent)
    : QObject(parent)
    , m_taste(profileStorageDir)
    , m_packPath(QStringLiteral(TP_INTOWN_PACK_DEFAULT))
    , m_interview(*this)
    , m_shortlist(*this)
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
        s_instance = new InTownViewModel(QString());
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
