#pragma once

#include <QHash>
#include <QString>
#include <QVariant>

class ISettingsStore
{
public:
    virtual ~ISettingsStore() = default;
    virtual QVariant value(const QString &key, const QVariant &fallback = {}) const = 0;
    virtual void setValue(const QString &key, const QVariant &value) = 0;
};

class QSettingsStore final : public ISettingsStore
{
public:
    QSettingsStore();
    QSettingsStore(const QString &org, const QString &app);

    QVariant value(const QString &key, const QVariant &fallback = {}) const override;
    void setValue(const QString &key, const QVariant &value) override;
    void remove(const QString &key);

private:
    QString m_org;
    QString m_app;
    bool m_named{false};
};

class MemorySettingsStore final : public ISettingsStore
{
public:
    QVariant value(const QString &key, const QVariant &fallback = {}) const override;
    void setValue(const QString &key, const QVariant &value) override;

private:
    QHash<QString, QVariant> m_values;
};
