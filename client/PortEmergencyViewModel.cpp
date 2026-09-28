#include "PortEmergencyViewModel.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QUrl>
#include <QDesktopServices>

namespace {

/// RFC 3966 visual separators out of a human-formatted number. The digits and
/// the leading + are what a dialer accepts (K6).
QString sanitizedTelNumber(const QString &rawNumber)
{
    QString out;
    out.reserve(rawNumber.size());
    for (const QChar &ch : rawNumber) {
        if (ch.isSpace() || ch == QLatin1Char('-') || ch == QLatin1Char('(')
            || ch == QLatin1Char(')') || ch == QLatin1Char('.')) {
            continue;
        }
        out.append(ch);
    }
    return out;
}

/// The itinerary's country per port, as the Ports list spells it. The contact
/// struct carries no country, so the directory of ten is the one table.
QString countryForPort(const QString &portName)
{
    if (portName.compare(QLatin1String("Halifax"), Qt::CaseInsensitive) == 0
        || portName.compare(QLatin1String("Sydney NS"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Canada");
    if (portName.compare(QLatin1String("Ponta Delgada"), Qt::CaseInsensitive) == 0
        || portName.compare(QLatin1String("Madeira"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Portugal");
    if (portName.compare(QLatin1String("Gibraltar"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("UK territory");
    if (portName.compare(QLatin1String("Motril"), Qt::CaseInsensitive) == 0
        || portName.compare(QLatin1String("Melilla"), Qt::CaseInsensitive) == 0
        || portName.compare(QLatin1String("Ibiza"), Qt::CaseInsensitive) == 0
        || portName.compare(QLatin1String("Palma de Mallorca"), Qt::CaseInsensitive) == 0
        || portName.compare(QLatin1String("Barcelona"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Spain");
    return QString();
}

} // namespace

PortEmergencyViewModel::PortEmergencyViewModel(QObject *parent)
    : QObject(parent)
{
}

PortEmergencyViewModel *PortEmergencyViewModel::create(QQmlEngine *, QJSEngine *)
{
    static PortEmergencyViewModel *instance = nullptr;
    if (!instance)
        instance = new PortEmergencyViewModel(nullptr);
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

void PortEmergencyViewModel::selectPort(const QString &portName)
{
    // Re-selecting the port already shown is a no-op: the drawer re-opens on
    // the same port and must not repaint (or re-notify) a thing.
    if (m_portName == portName)
        return;
    m_portName = portName;
    m_contact = PortAgentDirectory::contactForPort(portName);
    if (!m_selectedCategory.isEmpty()) {
        // A new port is a new phrasebook: the pill filter goes back to All.
        m_selectedCategory.clear();
        emit categoryChanged();
        emit phrasesChanged();
    }
    emit portChanged();
    emit phrasesChanged();
}

void PortEmergencyViewModel::setSelectedCategory(const QString &category)
{
    if (m_selectedCategory == category)
        return;
    m_selectedCategory = category;
    emit categoryChanged();
    emit phrasesChanged();
}

QVariantList PortEmergencyViewModel::phrases() const
{
    const QList<PhraseEntry> rows =
        m_phraseService.phrasesForPort(m_portName, m_selectedCategory);
    QVariantList out;
    out.reserve(rows.size());
    for (const PhraseEntry &entry : rows) {
        QVariantMap card;
        card.insert(QStringLiteral("category"), entry.category);
        card.insert(QStringLiteral("english"), entry.english);
        card.insert(QStringLiteral("translated"), entry.translated);
        card.insert(QStringLiteral("phonetic"), entry.phonetic);
        out.append(card);
    }
    return out;
}

void PortEmergencyViewModel::dialNumber(const QString &rawNumber)
{
    const QString sanitized = sanitizedTelNumber(rawNumber);
    if (sanitized.isEmpty())
        return;
#ifdef Q_OS_ANDROID
    // Android carries the telephony handler; a failed open falls through to
    // the same clipboard fallback a desktop always takes.
    if (QDesktopServices::openUrl(QUrl(QStringLiteral("tel:") + sanitized)))
        return;
#endif
    copyNumber(rawNumber);
}

void PortEmergencyViewModel::copyNumber(const QString &rawNumber)
{
    const QString sanitized = sanitizedTelNumber(rawNumber);
    if (sanitized.isEmpty())
        return;
    QGuiApplication::clipboard()->setText(sanitized);
    emit numberCopied();
}

void PortEmergencyViewModel::copyAddress()
{
    if (m_contact.address.isEmpty())
        return;
    QGuiApplication::clipboard()->setText(m_contact.address);
    emit addressCopied();
}

QString PortEmergencyViewModel::countryName() const
{
    return countryForPort(m_portName);
}
