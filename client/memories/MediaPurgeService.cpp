#include "memories/MediaPurgeService.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QImage>

#include <algorithm>
#include <cmath>

namespace {

constexpr qint64 kBurstWindowMs = 3000;
constexpr int kMinVideoDurationMs = 1500;

bool matchesScope(const CaptureRecord &rec, const QString &scopeId)
{
    const QString s = scopeId.trimmed();
    if (s.isEmpty())
        return true;
    if (s == QLatin1String("personal"))
        return rec.scopeKind.isEmpty() || rec.scopeKind == QLatin1String("personal");
    if (s == QLatin1String("couple"))
        return rec.scopeKind == QLatin1String("couple");
    if (s == QLatin1String("trip")) {
        return rec.scopeKind == QLatin1String("trip")
            || rec.scopeKind == QLatin1String("group");
    }
    if (!rec.scopeId.isEmpty())
        return rec.scopeId == s;
    return true;
}

qint64 effectiveBytes(const CaptureRecord &rec, const QString &mediaRoot)
{
    if (rec.bytes > 0)
        return rec.bytes;
    if (!mediaRoot.isEmpty() && !rec.path.isEmpty()) {
        const QFileInfo fi(QDir(mediaRoot).filePath(rec.path));
        if (fi.exists())
            return fi.size();
    }
    return 0;
}

bool isUnreadableOrEmptyFile(const CaptureRecord &rec, const QString &mediaRoot)
{
    if (!mediaRoot.isEmpty() && !rec.path.isEmpty()) {
        const QFileInfo fi(QDir(mediaRoot).filePath(rec.path));
        return !fi.exists() || !fi.isReadable() || fi.size() <= 0;
    }
    if (mediaRoot.isEmpty() && !rec.path.isEmpty() && rec.bytes <= 0)
        return true;
    return false;
}

bool hasClosedEyeFinding(const CaptureRecord &rec)
{
    if (!rec.screen.has_value())
        return false;
    return rec.screen->categories.contains(ScreenCategory::Unflattering);
}

qint64 captureEpochMs(const CaptureRecord &rec)
{
    const QString stamp = !rec.wallAt.isEmpty() ? rec.wallAt : rec.shipAt;
    if (stamp.isEmpty())
        return -1;
    const QDateTime dt = QDateTime::fromString(stamp, Qt::ISODate);
    return dt.isValid() ? dt.toMSecsSinceEpoch() : -1;
}

double imageQualityScore(const CaptureRecord &rec, const QString &mediaRoot)
{
    double score = static_cast<double>(effectiveBytes(rec, mediaRoot));
    if (!mediaRoot.isEmpty() && !rec.path.isEmpty() && rec.kind == QLatin1String("photo")) {
        const QString abs = QDir(mediaRoot).filePath(rec.path);
        const QImage img(abs);
        if (!img.isNull() && img.width() > 2 && img.height() > 2) {
            const QImage gray = img.scaled(qMin(128, img.width()),
                                           qMin(128, img.height()),
                                           Qt::KeepAspectRatio,
                                           Qt::FastTransformation)
                                    .convertToFormat(QImage::Format_Grayscale8);
            double edgeSum = 0.0;
            int samples = 0;
            for (int y = 1; y < gray.height() - 1; ++y) {
                const uchar *prev = gray.constScanLine(y - 1);
                const uchar *curr = gray.constScanLine(y);
                const uchar *next = gray.constScanLine(y + 1);
                for (int x = 1; x < gray.width() - 1; ++x) {
                    const int lap = 4 * int(curr[x]) - int(curr[x - 1]) - int(curr[x + 1])
                        - int(prev[x]) - int(next[x]);
                    edgeSum += double(lap * lap);
                    ++samples;
                }
            }
            const double sharpness = samples > 0 ? (edgeSum / double(samples)) : 0.0;
            const double pixels = double(img.width()) * double(img.height());
            score += pixels * 10.0 + sharpness * 1000.0;
        }
    }
    return score;
}

int pickBestClusterKeeper(const QVector<CaptureRecord> &members,
                          const CaptureIndex *index,
                          const QSet<QString> &albumLockedIds,
                          const QString &mediaRoot)
{
    int bestIdx = 0;
    bool bestLocked = false;
    bool bestCleanEyes = false;
    double bestScore = -1.0;

    for (int i = 0; i < members.size(); ++i) {
        const CaptureRecord &rec = members.at(i);
        const bool locked = (index && index->isProtected(rec.id))
            || albumLockedIds.contains(rec.id);
        const bool cleanEyes = !hasClosedEyeFinding(rec);
        const double score = imageQualityScore(rec, mediaRoot);

        bool take = (i == 0);
        if (!take) {
            if (locked != bestLocked) {
                take = locked;
            } else if (cleanEyes != bestCleanEyes) {
                take = cleanEyes;
            } else if (std::abs(score - bestScore) > 0.001) {
                take = score > bestScore;
            } else {
                take = rec.id < members.at(bestIdx).id;
            }
        }
        if (take) {
            bestIdx = i;
            bestLocked = locked;
            bestCleanEyes = cleanEyes;
            bestScore = score;
        }
    }
    return bestIdx;
}

} // namespace

QString MediaPurgeService::unbackedWarningText()
{
    return QStringLiteral("No Google Drive backup for this scope");
}

QString MediaPurgeService::manualTrashWarningText()
{
    return QStringLiteral("No Google Drive backup for this scope. Deleting removes this device copy.");
}

bool MediaPurgeService::isScopeBackedUp(const DriveBackupController *drive, const QString &scopeId)
{
    return drive && drive->hasTarget(scopeId);
}

QString MediaPurgeService::formatSummary(int reviewed, int proposed, int kept, qint64 recoveredBytes)
{
    const double mb = static_cast<double>(qMax<qint64>(0, recoveredBytes)) / (1024.0 * 1024.0);
    QString mbText;
    if (recoveredBytes <= 0) {
        mbText = QStringLiteral("0");
    } else if (std::abs(mb - std::round(mb)) < 0.05 && std::round(mb) >= 1.0) {
        mbText = QString::number(static_cast<qint64>(std::round(mb)));
    } else {
        mbText = QString::number(mb, 'f', 1);
    }
    return QStringLiteral("Reviewed %1, proposed %2, kept %3, %4 MB recovered")
        .arg(reviewed)
        .arg(proposed)
        .arg(kept)
        .arg(mbText);
}

PurgePlan MediaPurgeService::buildPlan(const CaptureIndex *index,
                                        const QSet<QString> &albumLockedIds,
                                        const DriveBackupController *drive,
                                        const QString &scopeId,
                                        const QString &dayDate,
                                        bool overrideUnbacked) const
{
    PurgePlan plan;
    const bool backedUp = isScopeBackedUp(drive, scopeId);
    if (!backedUp)
        plan.warningLine = unbackedWarningText();

    if (!index) {
        if (!backedUp && !overrideUnbacked)
            plan.withheldForUnbackedScope = true;
        return plan;
    }

    const QString dayFilter = dayDate.trimmed();
    const QString mediaRoot = index->mediaRoot();
    QVector<CaptureRecord> scoped;
    for (const CaptureRecord &rec : index->listVisible()) {
        if (!dayFilter.isEmpty() && rec.dayDate != dayFilter)
            continue;
        if (!matchesScope(rec, scopeId))
            continue;
        scoped.append(rec);
    }

    plan.reviewedCount = scoped.size();
    if (!backedUp && !overrideUnbacked) {
        plan.withheldForUnbackedScope = true;
        plan.keptCount = plan.reviewedCount;
        return plan;
    }

    QSet<QString> flaggedIds;
    auto isLocked = [&](const QString &id) {
        return index->isProtected(id) || albumLockedIds.contains(id);
    };
    auto addCandidate = [&](const CaptureRecord &rec,
                            const QString &reason,
                            const QString &keepId = {}) {
        if (rec.id.isEmpty() || flaggedIds.contains(rec.id) || isLocked(rec.id))
            return;
        flaggedIds.insert(rec.id);
        PurgeCandidate cand;
        cand.captureId = rec.id;
        cand.dayDate = rec.dayDate;
        cand.kind = rec.kind;
        cand.reason = reason;
        cand.clusterKeepId = keepId;
        cand.bytes = effectiveBytes(rec, mediaRoot);
        plan.candidates.append(cand);
        plan.proposedBytes += cand.bytes;
    };

    // 1. Technical failures: unreadable/0-byte files, ultra-short video clips, closed eyes.
    QSet<QString> brokenIds;
    for (const CaptureRecord &rec : scoped) {
        if (isUnreadableOrEmptyFile(rec, mediaRoot)) {
            brokenIds.insert(rec.id);
            addCandidate(rec, QStringLiteral("Empty or unreadable file"));
            continue;
        }
        if (rec.kind == QLatin1String("video") && rec.durationMs < kMinVideoDurationMs) {
            addCandidate(rec, QStringLiteral("Short video clip"));
            continue;
        }
        if (hasClosedEyeFinding(rec)) {
            addCandidate(rec, QStringLiteral("Eyes closed"));
        }
    }

    // 2. Exact / hash duplicate clusters (within day on day pass, cross-day on trip pass).
    QHash<QString, QVector<CaptureRecord>> bySha;
    for (const CaptureRecord &rec : scoped) {
        if (brokenIds.contains(rec.id))
            continue;
        const QString sha = rec.sha256.trimmed();
        if (!sha.isEmpty())
            bySha[sha].append(rec);
    }
    QStringList shaKeys = bySha.keys();
    shaKeys.sort();
    for (const QString &sha : shaKeys) {
        const QVector<CaptureRecord> &group = bySha[sha];
        if (group.size() < 2)
            continue;
        const int keepIdx = pickBestClusterKeeper(group, index, albumLockedIds, mediaRoot);
        const QString keepId = group.at(keepIdx).id;
        for (int i = 0; i < group.size(); ++i) {
            if (i == keepIdx)
                continue;
            addCandidate(group.at(i), QStringLiteral("Duplicate shot"), keepId);
        }
    }

    // 3. Burst photo clusters within 3 seconds on the same day.
    QHash<QString, QVector<CaptureRecord>> photosByDay;
    for (const CaptureRecord &rec : scoped) {
        if (rec.kind != QLatin1String("photo") || brokenIds.contains(rec.id)
            || flaggedIds.contains(rec.id) || rec.dayDate.isEmpty()) {
            continue;
        }
        if (captureEpochMs(rec) >= 0)
            photosByDay[rec.dayDate].append(rec);
    }
    QStringList dayKeys = photosByDay.keys();
    dayKeys.sort();
    for (const QString &dayKey : dayKeys) {
        QVector<CaptureRecord> dayPhotos = photosByDay.value(dayKey);
        std::sort(dayPhotos.begin(), dayPhotos.end(),
                  [](const CaptureRecord &a, const CaptureRecord &b) {
                      const qint64 ma = captureEpochMs(a);
                      const qint64 mb = captureEpochMs(b);
                      if (ma != mb)
                          return ma < mb;
                      return a.id < b.id;
                  });
        int start = 0;
        while (start < dayPhotos.size()) {
            int end = start;
            while (end + 1 < dayPhotos.size()) {
                const qint64 currMs = captureEpochMs(dayPhotos.at(end));
                const qint64 nextMs = captureEpochMs(dayPhotos.at(end + 1));
                if (nextMs - currMs <= kBurstWindowMs)
                    ++end;
                else
                    break;
            }
            if (end > start) {
                const QVector<CaptureRecord> cluster = dayPhotos.mid(start, end - start + 1);
                const int keepIdx = pickBestClusterKeeper(cluster, index, albumLockedIds, mediaRoot);
                const QString keepId = cluster.at(keepIdx).id;
                for (int i = 0; i < cluster.size(); ++i) {
                    if (i != keepIdx)
                        addCandidate(cluster.at(i), QStringLiteral("Burst extra"), keepId);
                }
            }
            start = end + 1;
        }
    }

    plan.proposedCount = plan.candidates.size();
    plan.keptCount = qMax(0, plan.reviewedCount - plan.proposedCount);
    return plan;
}

PurgeExecutionResult MediaPurgeService::executePurge(CaptureIndex *index,
                                                     const QSet<QString> &albumLockedIds,
                                                     const DriveBackupController *drive,
                                                     const QString &scopeId,
                                                     const QStringList &approvedIds,
                                                     const QString &dayDate,
                                                     bool overrideUnbacked) const
{
    const PurgePlan plan = buildPlan(index, albumLockedIds, drive, scopeId, dayDate, overrideUnbacked);
    PurgeExecutionResult result;
    result.reviewedCount = plan.reviewedCount;
    result.proposedCount = plan.proposedCount;
    result.warningLine = plan.warningLine;

    if (plan.withheldForUnbackedScope || !index) {
        result.executed = false;
        result.withheldForUnbackedScope = plan.withheldForUnbackedScope;
        result.keptCount = plan.reviewedCount;
        result.summaryLine = plan.withheldForUnbackedScope
            ? plan.warningLine
            : formatSummary(0, 0, 0, 0);
        return result;
    }

    const QSet<QString> approvedSet(approvedIds.begin(), approvedIds.end());
    for (const PurgeCandidate &cand : plan.candidates) {
        if (!approvedSet.contains(cand.captureId))
            continue;
        if (index->isProtected(cand.captureId) || albumLockedIds.contains(cand.captureId))
            continue;
        if (index->confirmTrash(cand.captureId)) {
            ++result.trashedCount;
            result.recoveredBytes += cand.bytes;
        }
    }

    result.executed = true;
    result.keptCount = qMax(0, result.reviewedCount - result.trashedCount);
    result.summaryLine = formatSummary(result.reviewedCount,
                                       result.proposedCount,
                                       result.keptCount,
                                       result.recoveredBytes);
    return result;
}
