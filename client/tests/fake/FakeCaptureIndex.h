#pragma once

#include "CaptureIndex.h"

#include <QDateTime>
#include <QUuid>

/// In-memory CaptureIndex for later inject. No disk.
class FakeCaptureIndex : public CaptureIndex
{
public:
    bool failNextAppend{false};

    bool append(const CaptureRecord &row) override
    {
        if (failNextAppend) {
            failNextAppend = false;
            return false;
        }
        CaptureRecord copy = row;
        if (copy.id.isEmpty())
            copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (copy.source.isEmpty())
            copy.source = QStringLiteral("app_capture");
        if (copy.reviewState.isEmpty())
            copy.reviewState = QStringLiteral("kept");
        if (copy.scopeKind.isEmpty())
            copy.scopeKind = QStringLiteral("personal");
        if (copy.backup.isEmpty())
            copy.backup = QStringLiteral("local_only");
        m_entries.append(copy);
        return true;
    }

    bool appendClock(const ClockObservation &obs) override
    {
        m_clocks.append(obs);
        return true;
    }

    QVector<CaptureRecord> listVisible() const override
    {
        QVector<CaptureRecord> out;
        for (const CaptureRecord &row : m_entries) {
            if (row.reviewState != QLatin1String("trash"))
                out.append(row);
        }
        return out;
    }

    QVector<CaptureRecord> listTrash() const override
    {
        QVector<CaptureRecord> out;
        for (const CaptureRecord &row : m_entries) {
            if (row.reviewState == QLatin1String("trash"))
                out.append(row);
        }
        return out;
    }

    CaptureRecord get(const QString &id) const override
    {
        for (const CaptureRecord &row : m_entries) {
            if (row.id == id)
                return row;
        }
        return {};
    }

    bool setCaption(const QString &id, const QString &text) override
    {
        const int i = indexOf(id);
        if (i < 0)
            return false;
        const QString trimmed = text.trimmed();
        if (trimmed.size() > 500)
            return false;
        m_entries[i].caption = trimmed;
        return true;
    }

    bool confirmTrash(const QString &id) override
    {
        const int i = indexOf(id);
        if (i < 0)
            return false;
        m_entries[i].reviewState = QStringLiteral("trash");
        m_entries[i].trashAfter = QDateTime::currentDateTimeUtc().addDays(7);
        return true;
    }

    bool restore(const QString &id) override
    {
        const int i = indexOf(id);
        if (i < 0)
            return false;
        if (m_entries[i].reviewState != QLatin1String("trash"))
            return false;
        m_entries[i].reviewState = QStringLiteral("kept");
        m_entries[i].trashAfter = QDateTime();
        return true;
    }

    int purgeExpired() override
    {
        const QDateTime now = QDateTime::currentDateTimeUtc();
        int n = 0;
        for (int i = m_entries.size() - 1; i >= 0; --i) {
            const CaptureRecord &row = m_entries[i];
            if (row.reviewState == QLatin1String("trash") && row.trashAfter.isValid()
                && row.trashAfter <= now) {
                m_entries.removeAt(i);
                ++n;
            }
        }
        return n;
    }

    bool ingestRemote(const CaptureRecord &row, const QByteArray &bytes) override
    {
        if (bytes.isEmpty())
            return false;
        int i = -1;
        if (!row.remoteId.isEmpty()) {
            for (int n = 0; n < m_entries.size(); ++n) {
                if (m_entries[n].remoteId == row.remoteId) {
                    i = n;
                    break;
                }
            }
        }
        if (i < 0 && !row.id.isEmpty()) {
            for (int n = 0; n < m_entries.size(); ++n) {
                if (m_entries[n].id == row.id) {
                    i = n;
                    break;
                }
            }
        }
        if (i >= 0 && m_entries[i].reviewState == QLatin1String("trash"))
            return false;
        CaptureRecord copy = row;
        if (i >= 0 && !m_entries[i].caption.isEmpty() && copy.caption.isEmpty())
            copy.caption = m_entries[i].caption;
        copy.screened = false;
        copy.screenState = QStringLiteral("unscreened");
        if (copy.id.isEmpty())
            copy.id = (i >= 0) ? m_entries[i].id
                               : QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (i >= 0)
            m_entries[i] = copy;
        else
            m_entries.append(copy);
        return true;
    }

    CaptureRecord findBySha256(const QString &sha256) const override
    {
        if (sha256.isEmpty())
            return {};
        for (const CaptureRecord &row : m_entries) {
            if (row.sha256.compare(sha256, Qt::CaseInsensitive) == 0)
                return row;
        }
        return {};
    }

    bool setTranscript(const QString &id, const QString &text) override
    {
        const int i = indexOf(id);
        if (i < 0)
            return false;
        m_entries[i].transcript = text.trimmed();
        return true;
    }

    bool appendAnchor(const ClockAnchor &anchor) override
    {
        ClockAnchor copy = anchor;
        if (copy.id.isEmpty())
            copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_anchors.append(copy);
        return true;
    }

    QVector<ClockAnchor> anchors() const override { return m_anchors; }

    QVector<ClockObservation> clocks() const { return m_clocks; }

private:
    int indexOf(const QString &id) const
    {
        for (int i = 0; i < m_entries.size(); ++i) {
            if (m_entries[i].id == id)
                return i;
        }
        return -1;
    }

    QVector<CaptureRecord> m_entries;
    QVector<ClockObservation> m_clocks;
    QVector<ClockAnchor> m_anchors;
};
