#pragma once

#include "PortAgentDirectory.h"
#include "PortPhrasebookService.h"

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>

/// Brief 23 K2. The port emergency drawer's single data source: it wraps
/// PortAgentDirectory::contactForPort() and PortPhrasebookService::phrasesForPort()
/// into QML-bindable properties, with one-tap dialing (K6) and clipboard copy
/// (K7). Compiled into the client, offline by construction: no network, no
/// database - both services are static, compiled-in facts.
class PortEmergencyViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(EmergencyPort)
    QML_SINGLETON

    Q_PROPERTY(QString portName READ portName NOTIFY portChanged)
    Q_PROPERTY(QString countryName READ countryName NOTIFY portChanged)
    Q_PROPERTY(QString agencyName READ agencyName NOTIFY portChanged)
    Q_PROPERTY(QString phone READ phone NOTIFY portChanged)
    Q_PROPERTY(QString emergencyPhone READ emergencyPhone NOTIFY portChanged)
    Q_PROPERTY(QString address READ address NOTIFY portChanged)
    Q_PROPERTY(QString localEmergencyNumber READ localEmergencyNumber NOTIFY portChanged)
    Q_PROPERTY(QString selectedCategory READ selectedCategory WRITE setSelectedCategory
                   NOTIFY categoryChanged)
    Q_PROPERTY(QVariantList phrases READ phrases NOTIFY phrasesChanged)

    // Brief 23 PR 2. The drawer's chrome words live here so the sheet paints
    // no text literals: the pill bar's labels, the composed call label, and
    // the copy toast. Like Today.journalLine, bound chrome is read off the
    // view model, not typed into QML.
    Q_PROPERTY(QVariantList categories READ categories CONSTANT)
    Q_PROPERTY(QString selectedCategoryLabel READ selectedCategoryLabel
                   NOTIFY categoryChanged)
    Q_PROPERTY(QString callLabel READ callLabel NOTIFY portChanged)
    Q_PROPERTY(QString copyToast READ copyToast CONSTANT)

public:
    explicit PortEmergencyViewModel(QObject *parent = nullptr);

    /// QML singleton access (the Skin pattern): one process-wide instance,
    /// engine never owns it.
    static PortEmergencyViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    Q_INVOKABLE void selectPort(const QString &portName);
    /// The pill bar spells the unfiltered state "All"; the phrasebook spells
    /// it with an empty category. One mapping, here, so QML carries no keys.
    Q_INVOKABLE void selectCategory(const QString &category);
    /// RFC 3966 dialing (K6). Strips whitespace, hyphens, and parentheses,
    /// then dispatches tel:<sanitized> via QDesktopServices::openUrl. On
    /// desktop platforms, or when the platform cannot open the URL, the
    /// sanitized number is copied to the clipboard and numberCopied() fires -
    /// a failed emergency dial must never fail silently.
    Q_INVOKABLE void dialNumber(const QString &rawNumber);
    Q_INVOKABLE void copyNumber(const QString &rawNumber);
    Q_INVOKABLE void copyAddress();

    QString portName() const { return m_portName; }
    QString countryName() const;
    QString agencyName() const { return m_contact.agencyName; }
    QString phone() const { return m_contact.phone; }
    QString emergencyPhone() const { return m_contact.emergencyPhone; }
    QString address() const { return m_contact.address; }
    QString localEmergencyNumber() const { return m_contact.localEmergencyNumber; }
    QString selectedCategory() const { return m_selectedCategory; }
    void setSelectedCategory(const QString &category);
    QVariantList phrases() const;
    QVariantList categories() const;
    QString selectedCategoryLabel() const;
    QString callLabel() const;
    QString copyToast() const;

signals:
    void portChanged();
    void categoryChanged();
    void phrasesChanged();
    void addressCopied();
    void numberCopied();

private:
    QString m_portName;
    PortAgentContact m_contact;
    QString m_selectedCategory;
    PortPhrasebookService m_phraseService;
};
