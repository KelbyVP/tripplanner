#pragma once

#include "JsonFileStore.h"
#include "capture/CaptureIndex.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>

/// In-memory CaptureIndex. No disk, so later PRs can inject without a temp
/// root. Same virtual surface as FileCaptureIndex.
class FakeCaptureIndex : public CaptureIndex
{
public:
    bool failNextAppend{false};
    QString root;
    QString lastCommitSrcPath;

    void setNowForTest(const QDateTime &now) { m_now = now; }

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
        if (trimmed.size() > 500)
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

    bool confirmTrash(const QString &id) override
    {
        const int at = indexOf(id);
        if (at < 0)
            return false;
        m_entries[at].reviewState = QStringLiteral("trash");
        m_entries[at].trashAfter = now().addDays(7).toString(Qt::ISODate);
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
        int at = -1;
        if (!row.remoteId.isEmpty()) {
            for (int i = 0; i < m_entries.size(); ++i) {
                if (m_entries.at(i).remoteId == row.remoteId) {
                    at = i;
                    break;
                }
            }
        }
        if (at < 0 && !row.id.isEmpty())
            at = indexOf(row.id);
        if (at >= 0 && m_entries.at(at).reviewState == QStringLiteral("trash"))
            return false;

        CaptureRecord stored = row;
        stored.screened = false;
        stored.screenState.clear();
        stored.backup = QStringLiteral("local_only");
        stored.scopeKind = QStringLiteral("personal");
        if (at >= 0) {
            const QString localCaption = m_entries.at(at).caption;
            const QString keepId = m_entries.at(at).id;
            if (!localCaption.isEmpty() && stored.caption.trimmed().isEmpty())
                stored.caption = localCaption;
            stored.id = keepId;
            m_entries[at] = stored;
            m_bytes.insert(keepId, bytes);
            return true;
        }
        if (stored.reviewState.isEmpty())
            stored.reviewState = QStringLiteral("kept");
        m_entries.append(stored);
        m_bytes.insert(stored.id, bytes);
        return true;
    }

    QVector<ClockObservation> clocks() const { return m_clocks; }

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
        return m_now.isValid() ? m_now : QDateTime::currentDateTimeUtc();
    }

    QVector<CaptureRecord> m_entries;
    QVector<ClockObservation> m_clocks;
    QHash<QString, QByteArray> m_bytes;
    QDateTime m_now;
};
