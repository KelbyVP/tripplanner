#include "InTownViewModel.h"

InTownViewModel *InTownViewModel::s_instance = nullptr;

InTownViewModel::InTownViewModel(QObject *parent)
    : QObject(parent)
{
    s_instance = this;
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
