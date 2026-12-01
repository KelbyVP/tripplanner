#pragma once

#include "JsonFileStore.h"
#include "capture/CaptureIndex.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonObject>
#include <QSet>

/// In-memory CaptureIndex. No disk, so later PRs can inject without a temp
/// root. Same virtual surface as FileCaptureIndex.
class FakeCaptureIndex : public CaptureIndex
{
public:
    bool failNextAppend{false};
    /// The backup writer's `save()` seam: when true, setBackupState and
    /// setBackupStates restore m_entries and report false/0, just like the
    /// real ledger's refused write.
    bool failNextSave{false};
    QString root;
    QString lastCommitSrcPath;

    void setClock(const IClock &clock) { m_now = clock.utcNow(); }

    QByteArray storedBytes(const QString &id) const { return m_bytes.value(id); }

    bool append(const CaptureRecord &row) override
    {
        if (failNextAppend) {
            failNextAppend = false;
            return false;
        }
        CaptureRecord stored = row;
        if (stored.reviewState.isEmpty())
            stored.reviewState = QStringLiteral("kept");
        if (stored.scopeKind.isEmpty())
            stored.scopeKind = QStringLiteral("personal");
        stored.backup = QStringLiteral("local_only");
        m_entries.append(stored);
        return true;
    }

    bool commitFile(CaptureRecord row,
                    const QByteArray &bytes,
                    const QByteArray &poster,
                    const QString &srcPath,
                    const ClockObservation &clock) override
    {
        lastCommitSrcPath = srcPath;
        if (bytes.isEmpty() && srcPath.isEmpty())
            return false;

        QString mediaAbs;
        QString posterAbs;
        if (!root.isEmpty() && !row.poster.isEmpty() && !poster.isEmpty()) {
            posterAbs = QDir(root).filePath(row.poster);
            if (!JsonFileStore::writeBytes(posterAbs, poster))
                return false;
        }
        if (!root.isEmpty()) {
            mediaAbs = QDir(root).filePath(row.path);
            bool placed = false;
            if (!srcPath.isEmpty()) {
                const QString parent = QFileInfo(mediaAbs).absolutePath();
                if (!QDir(parent).exists() && !QDir().mkpath(parent)) {
                    if (!posterAbs.isEmpty())
                        QFile::remove(posterAbs);
                    return false;
                }
                placed = QFile::rename(srcPath, mediaAbs)
                    || (QFile::copy(srcPath, mediaAbs) && QFile::remove(srcPath));
            } else {
                placed = JsonFileStore::writeBytes(mediaAbs, bytes);
            }
            if (!placed) {
                if (!posterAbs.isEmpty())
                    QFile::remove(posterAbs);
                return false;
            }
        }
        if (failNextAppend) {
            failNextAppend = false;
            if (!mediaAbs.isEmpty()) {
                if (!srcPath.isEmpty()) {
                    if (!QFile::rename(mediaAbs, srcPath)
                        && QFile::copy(mediaAbs, srcPath))
                        QFile::remove(mediaAbs);
                } else {
                    QFile::remove(mediaAbs);
                }
            }
            if (!posterAbs.isEmpty())
                QFile::remove(posterAbs);
            return false;
        }
        CaptureRecord stored = row;
        if (stored.reviewState.isEmpty())
            stored.reviewState = QStringLiteral("kept");
        if (stored.scopeKind.isEmpty())
            stored.scopeKind = QStringLiteral("personal");
        stored.backup = QStringLiteral("local_only");
        m_entries.append(stored);
        m_bytes.insert(stored.id, bytes);
        m_clocks.append(clock);
        return true;
    }

    bool appendClock(const ClockObservation &obs) override
    {
        m_clocks.append(obs);
        return true;
    }

    QVector<ClockObservation> listClocks() const override { return m_clocks; }
    QVector<ClockObservation> clocks() const { return m_clocks; }

    QVector<CaptureRecord> listVisible() const override
    {
        QVector<CaptureRecord> out;
        for (const CaptureRecord &row : m_entries) {
            if (row.reviewState != QStringLiteral("trash"))
                out.append(row);
        }
        return out;
    }

    QVector<CaptureRecord> listTrash() const override
    {
        QVector<CaptureRecord> out;
        for (const CaptureRecord &row : m_entries) {
            if (row.reviewState == QStringLiteral("trash"))
                out.append(row);
        }
        return out;
    }

    CaptureRecord get(const QString &id) const override
    {
        const int at = indexOf(id);
        if (at < 0)
            return {};
        return m_entries.at(at);
    }

    bool setCaption(const QString &id, const QString &text) override
    {
        const int at = indexOf(id);
        if (at < 0)
            return false;
        const QString trimmed = text.trimmed();
        if (trimmed.size() > kCaptionMaxChars)
            return false;
        m_entries[at].caption = trimmed;
        return true;
    }

    bool setTranscript(const QString &id, const QString &text) override
    {
        const int at = indexOf(id);
        if (at < 0)
            return false;
        m_entries[at].transcript = text.trimmed();
        return true;
    }

    /// How many times a screening pass was handed to this index, and how many
    /// rows each of those passes touched. A gallery that writes once per item
    /// instead of once per pass shows up here as a count, not as a slow run
    /// nobody measures.
    int verdictPasses{0};

    int setScreenVerdicts(const QVector<QPair<QString, ScreenVerdict>> &verdicts) override
    {
        ++verdictPasses;
        return CaptureIndex::setScreenVerdicts(verdicts);
    }

    bool setScreenVerdict(const QString &id, const ScreenVerdict &verdict) override
    {
        for (CaptureRecord &row : m_entries) {
            if (row.id != id)
                continue;
            row.screen = verdict;
            row.screened = true;
            row.screenState = verdict.outcome == ScreenOutcome::Proposed
                ? QStringLiteral("screened")
                : QStringLiteral("held_back");
            return true;
        }
        return false;
    }

    bool setBackupState(const QString &id, const QString &state) override
    {
        const QVector<CaptureRecord> before = m_entries;
        const int at = indexOf(id);
        if (at < 0)
            return false;
        m_entries[at].backup = state;
        if (failNextSave) {
            failNextSave = false;
            m_entries = before;
            return false;
        }
        return true;
    }

    int setBackupStates(const QVector<QPair<QString, QString>> &states) override
    {
        const QVector<CaptureRecord> before = m_entries;
        int written = 0;
        for (const QPair<QString, QString> &pair : states) {
            const int at = indexOf(pair.first);
            if (at < 0)
                continue;
            m_entries[at].backup = pair.second;
            ++written;
        }
        if (written < 1)
            return 0;
        if (failNextSave) {
            failNextSave = false;
            m_entries = before;
            return 0;
        }
        return written;
    }

    bool confirmTrash(const QString &id) override
    {
        const int at = indexOf(id);
        if (at < 0)
            return false;
        if (m_protected.contains(id))
            return false;
        m_entries[at].reviewState = QStringLiteral("trash");
        m_entries[at].trashAfter = now().addDays(kTrashRetentionDays).toString(Qt::ISODate);
        return true;
    }

    bool restore(const QString &id) override
    {
        const int at = indexOf(id);
        if (at < 0)
            return false;
        if (m_entries.at(at).reviewState != QStringLiteral("trash"))
            return false;
        m_entries[at].reviewState = QStringLiteral("kept");
        m_entries[at].trashAfter.clear();
        return true;
    }

    int purgeExpired() override
    {
        const QDateTime t = now();
        int removed = 0;
        for (int i = m_entries.size() - 1; i >= 0; --i) {
            if (m_entries.at(i).reviewState != QStringLiteral("trash"))
                continue;
            const QDateTime after =
                QDateTime::fromString(m_entries.at(i).trashAfter, Qt::ISODate);
            if (!after.isValid() || after > t)
                continue;
            QJsonObject stone;
            stone.insert(QStringLiteral("id"), m_entries.at(i).id);
            stone.insert(QStringLiteral("remote_id"), m_entries.at(i).remoteId);
            stone.insert(QStringLiteral("deleted_at"), t.toString(Qt::ISODate));
            stone.insert(QStringLiteral("device_local_id"), m_entries.at(i).deviceLocalId);
            m_tombstones.append(stone);
            m_bytes.remove(m_entries.at(i).id);
            m_entries.removeAt(i);
            ++removed;
        }
        return removed;
    }

    bool canPromote(const QString &id) const override
    {
        const CaptureRecord row = get(id);
        if (row.id.isEmpty())
            return false;
        return row.screenState == QLatin1String("screened");
    }

    bool ingestRemote(const CaptureRecord &row, const QByteArray &bytes) override
    {
        if (bytes.isEmpty() || row.remoteId.isEmpty())
            return false;
        if (!authedUserId.isEmpty() && row.createdBy != authedUserId)
            return false;
        for (const QJsonObject &stone : m_tombstones) {
            if (stone.value(QStringLiteral("id")).toString() == row.id
                || (!row.remoteId.isEmpty()
                    && stone.value(QStringLiteral("remote_id")).toString() == row.remoteId))
                return false;
        }
        int at = -1;
        for (int i = 0; i < m_entries.size(); ++i) {
            if (m_entries.at(i).remoteId == row.remoteId) {
                at = i;
                break;
            }
        }
        if (at < 0)
            return false;
        if (m_entries.at(at).reviewState == QStringLiteral("trash"))
            return false;

        CaptureRecord stored = row;
        stored.screened = false;
        stored.screenState.clear();
        stored.screen.reset(); // Brief 19 K10, same as FileCaptureIndex.
        stored.backup = QStringLiteral("local_only");
        stored.scopeKind = QStringLiteral("personal");
        const QString localCaption = m_entries.at(at).caption;
        const QString keepId = m_entries.at(at).id;
        const QString remoteCaption = stored.caption.trimmed();
        if (!localCaption.isEmpty() && remoteCaption.isEmpty()) {
            stored.caption = localCaption;
        } else if (!localCaption.isEmpty() && !remoteCaption.isEmpty()
                   && localCaption != remoteCaption) {
            stored.caption = localCaption;
            QJsonObject conflict;
            conflict.insert(QStringLiteral("entity_ref"), keepId);
            conflict.insert(QStringLiteral("field"), QStringLiteral("caption"));
            m_conflicts.append(conflict);
        }
        stored.id = keepId;
        m_entries[at] = stored;
        m_bytes.insert(keepId, bytes);
        return true;
    }

    QString mediaRoot() const override { return root; }
    bool isProtected(const QString &id) const override { return m_protected.contains(id); }
    QVector<QJsonObject> tombstones() const override { return m_tombstones; }
    QVector<QJsonObject> conflicts() const override { return m_conflicts; }
    void setProtected(const QString &id, bool on)
    {
        if (on)
            m_protected.insert(id);
        else
            m_protected.remove(id);
    }
    QString authedUserId;

private:
    int indexOf(const QString &id) const
    {
        for (int i = 0; i < m_entries.size(); ++i) {
            if (m_entries.at(i).id == id)
                return i;
        }
        return -1;
    }

    QDateTime now() const
    {
        return m_now.isValid() ? m_now : systemClock().utcNow();
    }

    QVector<CaptureRecord> m_entries;
    QVector<ClockObservation> m_clocks;
    QVector<QJsonObject> m_tombstones;
    QVector<QJsonObject> m_conflicts;
    QSet<QString> m_protected;
    QHash<QString, QByteArray> m_bytes;
    QDateTime m_now;
};
