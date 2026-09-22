#include "InTownViewModel.h"

InTownViewModel *InTownViewModel::s_instance = nullptr;

InTownViewModel::InTownViewModel(QObject *parent)
    : QObject(parent)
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

InTownViewModel *InTownViewModel::create(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(engine);
    Q_UNUSED(scriptEngine);
    return instance();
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
}

void InTownViewModel::clearLookLock()
{
    m_isLookLocked = false;
    setPlaceName(QString());
    setAshore(QString(), QString());
    setIsEmpty(true);
    emit lookLockedChanged();
}

