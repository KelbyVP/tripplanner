#include "TodayViewModel.h"
#include "FixtureBind.h"
#include "FixtureTrip.h"
#include "HeroResolve.h"
#include "SkinController.h"
#include "TripDataParser.h"

#include <QLocale>

OccasionModel::OccasionModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void OccasionModel::setRows(const QVector<Occasion> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

void OccasionModel::refreshColors()
{
    if (m_rows.isEmpty())
        return;
    const QList<int> roles{TimeColorRole, NameColorRole, MeridiemColorRole};
    emit dataChanged(index(0, 0), index(m_rows.size() - 1, 0), roles);
}

const Occasion *OccasionModel::at(int row) const
{
    if (row < 0 || row >= m_rows.size())
        return nullptr;
    return &m_rows.at(row);
}

int OccasionModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant OccasionModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.model() != this)
        return QVariant();
    const Occasion *occasion = at(index.row());
    if (!occasion)
        return QVariant();
    const SkinTokens &tokens = SkinController::instance()->tokens();
    switch (role) {
    case TimeRole:
        return occasion->time;
    case ClockRole:
        return occasion->clock;
    case MeridiemRole:
        return occasion->meridiem;
    case NameRole:
        return occasion->name;
    case NoteRole:
        return occasion->note;
    case EyebrowRole:
        return occasion->eyebrow;
    case DetailRole:
        return occasion->detail;
    case CriticalRole:
        return occasion->critical;
    case TimeColorRole:
        return occasion->critical ? tokens.penRed : tokens.navy;
    case NameColorRole:
        return occasion->critical ? tokens.penRed : tokens.ink;
    case MeridiemColorRole:
        return occasion->critical ? tokens.penRed : tokens.muted;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> OccasionModel::roleNames() const
{
    return {
        {TimeRole, "time"},
        {ClockRole, "clock"},
        {MeridiemRole, "meridiem"},
        {NameRole, "name"},
        {NoteRole, "note"},
        {EyebrowRole, "eyebrow"},
        {DetailRole, "detail"},
        {CriticalRole, "critical"},
        {TimeColorRole, "timeColor"},
        {NameColorRole, "nameColor"},
        {MeridiemColorRole, "meridiemColor"},
    };
}

TodayViewModel::TodayViewModel(QObject *parent)
    : QObject(parent)
    , m_occasions(this)
{
    connect(SkinController::instance(), &SkinController::skinChanged,
            &m_occasions, &OccasionModel::refreshColors);
}

TodayViewModel *TodayViewModel::create(QQmlEngine *, QJSEngine *)
{
    auto *viewModel = new TodayViewModel(nullptr);
    viewModel->setFixture(FixtureTrip::instance());
    return viewModel;
}

void TodayViewModel::setFixture(FixtureTrip *fixture)
{
    attachFixture(m_fixture, fixture, this, &TodayViewModel::notifyAll);
    notifyAll();
}

void TodayViewModel::notifyAll()
{
    m_occasions.setRows(m_fixture ? m_fixture->data().occasions : QVector<Occasion>{});
    const int last = m_occasions.rowCount() - 1;
    int selected = m_selectedOccasion;
    if (last < 0)
        selected = -1;
    else if (selected > last)
        selected = last;
    else if (selected < -1)
        selected = -1;
    const bool selectionChanged = selected != m_selectedOccasion;
    m_selectedOccasion = selected;
    emit fixtureChanged();
    emit dateLabelChanged();
    emit journalChanged();
    emit occasionsChanged();
    if (selectionChanged)
        emit selectedOccasionChanged();
    emit detailChanged();
}

QString TodayViewModel::dateLabel() const
{
    if (!m_fixture || !m_fixture->data().date.isValid())
        return QString();
    // Voyage date, not the system clock. QLocale::c so banners do not follow the machine.
    return QLocale::c().toString(m_fixture->data().date, QStringLiteral("dddd, MMMM d"));
}

QString TodayViewModel::fixtureBanner() const
{
    return m_fixture ? m_fixture->data().label : QString();
}

QString TodayViewModel::journalLine() const
{
    if (!m_fixture)
        return QString();
    return QStringLiteral("%1 · day %2 of %3")
        .arg(m_fixture->data().shipShortName)
        .arg(m_fixture->data().dayNumber)
        .arg(m_fixture->data().dayCount);
}

QString TodayViewModel::stampPlace() const
{
    if (!m_fixture)
        return QString();
    return splitOnce(m_fixture->data().portTitle, QLatin1Char(',')).first.toUpper();
}

QString TodayViewModel::stampRegion() const
{
    if (!m_fixture)
        return QString();
    return splitOnce(m_fixture->data().portTitle, QLatin1Char(',')).second.trimmed().toUpper();
}

QString TodayViewModel::stampDate() const
{
    if (!m_fixture || !m_fixture->data().date.isValid())
        return QString();
    return QLocale::c().toString(m_fixture->data().date, QStringLiteral("dd MMM yyyy")).toUpper();
}

QString TodayViewModel::postcardCaption() const
{
    if (!m_fixture)
        return QString();
    return splitOnce(m_fixture->data().portTitle, QLatin1Char(',')).first
        + QStringLiteral(" — ") + m_fixture->data().postcardNote;
}

QString TodayViewModel::heroSource() const
{
    if (!m_fixture)
        return QString();
    const QString rel = resolveHero(m_fixture->data(), m_fixture->manifest()).relativePath;
    if (rel.isEmpty())
        return QString();
    return QStringLiteral("qrc:/qt/qml/TripPlanner/assets/") + rel;
}

QString TodayViewModel::ashoreRange() const
{
    return m_fixture ? m_fixture->data().ashoreRange : QString();
}

QAbstractItemModel *TodayViewModel::occasions() const
{
    return const_cast<OccasionModel *>(&m_occasions);
}

void TodayViewModel::setSelectedOccasion(int index)
{
    if (m_selectedOccasion == index)
        return;
    m_selectedOccasion = index;
    emit selectedOccasionChanged();
    emit detailChanged();
}

QString TodayViewModel::detailTime() const
{
    const Occasion *occasion = m_occasions.at(m_selectedOccasion);
    return occasion ? occasion->time : QString();
}

QString TodayViewModel::detailName() const
{
    const Occasion *occasion = m_occasions.at(m_selectedOccasion);
    return occasion ? occasion->name : QString();
}

QString TodayViewModel::detailBody() const
{
    const Occasion *occasion = m_occasions.at(m_selectedOccasion);
    if (!occasion)
        return QString();
    return occasion->detail.isEmpty() ? occasion->note : occasion->detail;
}

QString TodayViewModel::closeLabel() const
{
    return QStringLiteral("Close");
}

QString TodayViewModel::toastVoiceStart() const
{
    return QStringLiteral("Recording voice (fixture)");
}

QString TodayViewModel::toastVoiceSaved() const
{
    return QStringLiteral("Voice note saved (fixture)");
}

QString TodayViewModel::toastPhoto() const
{
    return QStringLiteral("Photo (fixture)");
}

QString TodayViewModel::toastVideo() const
{
    return QStringLiteral("Video (fixture)");
}
