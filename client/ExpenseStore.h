#pragma once

#include "store/CatalogSyncMarks.h"
#include "store/ScopedCatalogStore.h"

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

struct ExpenseEntry {
    QString id;
    QString tripId;
    QDate date;
    double amount{0.0};
    QString currency{QStringLiteral("EUR")};
    QString note;
    QString splitRule;
    QString category;
    QString paidBy;
    QStringList participants;
    bool isCash{false};
    QString receiptPath;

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
    /// Wipes this device's local mirror and its sync ledger, and nothing else.
    /// It never deletes anything on the server: rows dropped here come back on
    /// the next refresh, and a pending delete or unpushed edit is abandoned
    /// with them. Traveler deletes go through remove*(), which tombstones the
    /// row so it is pushed. Nothing in the app calls clear() today; it is the
    /// local reset the tests and a future sign-out rely on.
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
