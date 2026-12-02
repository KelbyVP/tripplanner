#include "PortEmergencyViewModel.h"

#include "PortPack.h"
#include "ui/QmlSingleton.h"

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

QString countryForPort(const QString &portName)
{
    return PortPack::countryFor(portName);
}

} // namespace

PortEmergencyViewModel::PortEmergencyViewModel(QObject *parent)
    : QObject(parent)
{
}

PortEmergencyViewModel *PortEmergencyViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<PortEmergencyViewModel>(engine, [] {
        return new PortEmergencyViewModel(nullptr);
    });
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
