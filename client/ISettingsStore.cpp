#include "ISettingsStore.h"

#include <QHash>
#include <QSettings>

QSettingsStore::QSettingsStore() = default;

QSettingsStore::QSettingsStore(const QString &org, const QString &app)
    : m_org(org)
    , m_app(app)
    , m_named(true)
{
}

QVariant QSettingsStore::value(const QString &key, const QVariant &fallback) const
{
    if (m_named) {
        const QSettings settings(m_org, m_app);
        return settings.value(key, fallback);
    }
    const QSettings settings;
    return settings.value(key, fallback);
}

void QSettingsStore::setValue(const QString &key, const QVariant &value)
{
    if (m_named) {
        QSettings settings(m_org, m_app);
        settings.setValue(key, value);
        return;
    }
    QSettings settings;
    settings.setValue(key, value);
}

void QSettingsStore::remove(const QString &key)
{
    if (m_named) {
        QSettings settings(m_org, m_app);
        settings.remove(key);
        return;
    }
    QSettings settings;
    settings.remove(key);
}

QVariant MemorySettingsStore::value(const QString &key, const QVariant &fallback) const
{
    return m_values.value(key, fallback);
}

void MemorySettingsStore::setValue(const QString &key, const QVariant &value)
{
    m_values.insert(key, value);
}
