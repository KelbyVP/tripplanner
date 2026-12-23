#include "ExpenseStore.h"

#include "AppPaths.h"
#include "ExpenseCodec.h"

#include <algorithm>

ExpenseStore *ExpenseStore::defaultStore()
{
    static ExpenseStore store;
    return &store;
}

ExpenseStore::ExpenseStore(QObject *parent)
    : QObject(parent)
    , m_backend(QStringLiteral("expenses"), QStringLiteral("expenses"))
{
    load();
}

void ExpenseStore::setStoragePath(const QString &path)
{
    if (m_storagePath == path)
        return;
    m_storagePath = path;
    load();
    emit expensesChanged();
}

QString ExpenseStore::storagePath() const
{
    return m_storagePath.isEmpty() ? defaultStoragePath() : m_storagePath;
}

QString ExpenseStore::databasePath() const
{
    return m_backend.databasePath();
}

void ExpenseStore::setScopeId(const QString &scopeId)
{
    const QString normalized = ScopedCatalogStore::normalizeScopeId(scopeId);
    if (m_scopeId == normalized)
        return;
    m_scopeId = normalized;
    load();
    emit expensesChanged();
}

QVector<ExpenseEntry> ExpenseStore::forTrip(const QString &tripId) const
{
    QVector<ExpenseEntry> out;
    for (const ExpenseEntry &e : m_expenses) {
        if (!tripId.isEmpty() && e.tripId != tripId)
            continue;
        out.append(e);
    }
    std::sort(out.begin(), out.end(), [](const ExpenseEntry &a, const ExpenseEntry &b) {
        if (a.date != b.date)
            return a.date > b.date;
        return a.id < b.id;
    });
    return out;
}

void ExpenseStore::saveExpense(const ExpenseEntry &expense, CatalogWriteOrigin origin,
                               const QString &remoteUpdated)
{
    if (expense.id.trimmed().isEmpty() || expense.amount <= 0.0 || expense.currency.trimmed().isEmpty())
        return;

    ExpenseEntry normalized = expense;
    normalized.currency = normalized.currency.trimmed().toUpper();
    normalized.category = normalized.category.trimmed().toLower();
    normalized.paidBy = normalized.paidBy.trimmed();
    normalized.participants = ExpenseCodec::cleanParticipantList(normalized.participants);
    normalized.receiptPath = normalized.receiptPath.trimmed();

    m_backend.configure(storagePath(), m_scopeId);
    CatalogSyncMarks marks(m_backend);
    if (origin == CatalogWriteOrigin::Remote && marks.tombstoned(normalized.id))
        return;

    bool found = false;
    for (int i = 0; i < m_expenses.size(); ++i) {
        if (m_expenses.at(i).id == normalized.id) {
            m_expenses[i] = normalized;
            found = true;
            break;
        }
    }
    if (!found)
        m_expenses.append(normalized);

    m_backend.upsert(normalized.id, normalized.toJson());
    if (origin == CatalogWriteOrigin::Remote)
        marks.noteRemote(normalized.id, remoteUpdated);
    else
        marks.noteLocal(normalized.id);
    emit expensesChanged();
}

void ExpenseStore::removeExpense(const QString &id)
{
    const auto before = m_expenses.size();
    m_expenses.erase(std::remove_if(m_expenses.begin(), m_expenses.end(),
                                    [&](const ExpenseEntry &e) { return e.id == id; }),
                     m_expenses.end());
    if (m_expenses.size() == before)
        return;

    m_backend.configure(storagePath(), m_scopeId);
    m_backend.remove(id);
    CatalogSyncMarks(m_backend).noteTombstone(id);
    emit expensesChanged();
}

void ExpenseStore::clear()
{
    m_expenses.clear();
    m_backend.configure(storagePath(), m_scopeId);
    m_backend.clearScope();
    CatalogSyncMarks(m_backend).clear();
    emit expensesChanged();
}

void ExpenseStore::load()
{
    m_expenses.clear();
    m_backend.configure(storagePath(), m_scopeId);
    const QVector<QJsonObject> rows = m_backend.loadAll();
    for (const QJsonObject &obj : rows) {
        const ExpenseEntry e = ExpenseEntry::fromJson(obj);
        if (!e.id.isEmpty() && e.amount > 0.0 && !e.currency.isEmpty())
            m_expenses.append(e);
    }

    QStringList ids;
    ids.reserve(m_expenses.size());
    for (const ExpenseEntry &e : m_expenses)
        ids.append(e.id);
    CatalogSyncMarks(m_backend).migrateLegacyRows(ids);
}

CatalogSyncMarks ExpenseStore::syncMarks() const
{
    m_backend.configure(storagePath(), m_scopeId);
    return CatalogSyncMarks(m_backend);
}

QString ExpenseStore::defaultStoragePath() const
{
    return AppPaths::appData() + QStringLiteral("/expenses.sqlite");
}
