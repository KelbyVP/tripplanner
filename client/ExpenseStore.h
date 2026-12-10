#pragma once

#include "store/CatalogSyncMarks.h"
#include "store/ScopedCatalogStore.h"

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

struct ExpenseEntry {
    QString id;
    QString tripId;
    QDate date;
    double amount{0.0};
    QString currency{QStringLiteral("EUR")};
    QString note;
    QString splitRule;

    QJsonObject toJson() const;
    static ExpenseEntry fromJson(const QJsonObject &obj);
};

class ExpenseStore : public QObject
{
    Q_OBJECT

public:
    explicit ExpenseStore(QObject *parent = nullptr);
    static ExpenseStore *defaultStore();

    void setStoragePath(const QString &path);
    QString storagePath() const;
    QString databasePath() const;

    void setScopeId(const QString &scopeId);
    QString scopeId() const { return m_scopeId; }

    QVector<ExpenseEntry> expenses() const { return m_expenses; }
    QVector<ExpenseEntry> forTrip(const QString &tripId) const;

    void saveExpense(const ExpenseEntry &expense,
                     CatalogWriteOrigin origin = CatalogWriteOrigin::Local,
                     const QString &remoteUpdated = QString());
    void removeExpense(const QString &id);
    void clear();

    CatalogSyncMarks syncMarks() const;

signals:
    void expensesChanged();

private:
    void load();
    QString defaultStoragePath() const;

    QVector<ExpenseEntry> m_expenses;
    QString m_storagePath;
    QString m_scopeId{QStringLiteral("default")};
    mutable ScopedCatalogStore m_backend;
};
