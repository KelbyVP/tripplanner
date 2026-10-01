#pragma once

#include <kvp/core/result.h>
#include <kvp/store/keyvaluestore.h>

#include <QHash>
#include <QString>

/// A persisted key/value store over JsonFileStore.
///
/// This is the Drive backup's secret backing (PR 4): a connect stores the OAuth
/// token under a minted token_ref so a later process can resolve that same
/// reference at send time, and a second controller on the same root reads the
/// target and the decline back. One class, one atomic JSON file, so there is
/// one place that writes and one place that reads.
///
/// The store is fail-closed: an empty or unreadable root means a lookup fails,
/// never that a caller is handed a fabricated value. A write that cannot commit
/// rolls the in-memory value back, so a process killed mid-write never leaves a
/// half-remembered secret that the next read would believe.
class FileKeyValueStore final : public kvp::store::IKeyValueStore
{
public:
    /// Reads <path>, if it is a valid JSON object, into memory. A missing,
    /// empty, or unreadable root is an empty store - every lookup fails.
    explicit FileKeyValueStore(const QString &path);

    kvp::Result<QString> value(const QString &key) override;
    kvp::Result<void> setValue(const QString &key, const QString &value) override;

private:
    QString m_path;
    QHash<QString, QString> m_values;
};
