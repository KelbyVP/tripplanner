#include "LibraryScanner.h"

#include "DuplicateGrouper.h"
#include "EyeState.h"
#include "FrameScore.h"

#include <QCryptographicHash>
#include <QHash>
#include <QImage>
#include <QMetaType>

namespace {

QString shaHex(const QByteArray &bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

InstantInput filledInstant(const LibraryItem &item)
{
    InstantInput in = item.instant;
    in.isVideo = item.isVideo;
    if (in.dateTakenMs == 0)
        in.dateTakenMs = item.dateTakenMs;
    if (in.mtimeMs == 0)
        in.mtimeMs = item.mtimeMs;
    if (in.videoDateTakenMs == 0)
        in.videoDateTakenMs = item.dateTakenMs;
    return in;
}

bool identityItem(const LibraryItem &item)
{
    return !item.relativePath.isEmpty();
}

bool passesWatermark(const LibraryItem &item, const ScanState *state, bool versionChanged)
{
    if (!state)
        return true;
    if (identityItem(item)) {
        const QString digest = shaHex(item.bytes);
        return !state->identitySeen(item.folderRoot, item.relativePath, item.byteSize, digest);
    }
    const int api = item.apiLevel;
    if (api > 0 && api < 30) {
        const qint64 margin = 48LL * 3600 * 1000;
        return item.dateAddedMs > (state->dateAddedMark - margin);
    }
    if (versionChanged)
        return true;
    return item.generationAdded > state->generationAdded;
}

QImage thumbImage(const LibraryItem &item)
{
    if (item.thumbnail.isEmpty())
        return {};
    return QImage::fromData(item.thumbnail);
}

} // namespace

LibraryScanner::LibraryScanner(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<LibraryItem>("LibraryItem");
    qRegisterMetaType<QVector<LibraryItem>>("QVector<LibraryItem>");
}

LibraryScanner::~LibraryScanner() = default;

bool scanAllowed(ScanAccess access)
{
    return access == ScanAccess::Full || access == ScanAccess::Legacy;
}

QVector<ScanProposal> buildProposals(const QVector<LibraryItem> &raw, const ScanContext &ctx,
                                     QVector<LibraryItem> *offered)
{
    QVector<LibraryItem> kept;
    for (const LibraryItem &item : raw) {
        const InstantFacts facts = resolveInstant(filledInstant(item), ctx.days);
        if (!facts.utc.isValid() || !inWidenedWindow(facts.utc, ctx.trip))
            continue;
        if (!passesWatermark(item, ctx.state, ctx.versionChanged))
            continue;
        kept.append(item);
    }
    QHash<QString, LibraryItem> byId;
    QVector<GroupableFrame> frames;
    for (const LibraryItem &item : kept) {
        byId.insert(item.itemId, item);
        GroupableFrame f;
        f.id = item.itemId;
        f.filename = item.filename;
        f.instant = resolveInstant(filledInstant(item), ctx.days).utc;
        f.isVideo = item.isVideo;
        f.thumbnail = item.thumbnail;
        f.hashBits = item.hashBits;
        f.byteSize = item.byteSize > 0 ? item.byteSize : item.bytes.size();
        frames.append(f);
    }
    DuplicateGrouper grouper;
    const QVector<DuplicateGroup> groups = grouper.group(frames);
    QVector<ScanProposal> props;
    if (offered)
        offered->clear();
    for (const DuplicateGroup &g : groups) {
        QVector<ScoredFrame> scored;
        for (const QString &id : g.memberIds) {
            const LibraryItem &item = byId[id];
            ScoredFrame s;
            s.id = id;
            s.bytes = item.byteSize > 0 ? item.byteSize : item.bytes.size();
            s.instant = resolveInstant(filledInstant(item), ctx.days).utc;
            const QImage img = thumbImage(item);
            s.laplacian = FrameScore::laplacianVariance(img);
            if (ctx.eyes)
                s.closedEye = ctx.eyes->classify(id, img) == EyeResult::Closed;
            scored.append(s);
        }
        ScanProposal p;
        p.suggestedId = FrameScore::suggest(scored);
        p.itemId = p.suggestedId;
        p.groupMemberIds = g.memberIds;
        p.route = QStringLiteral("scan");
        const LibraryItem lead = byId.value(p.itemId);
        const InstantFacts facts = resolveInstant(filledInstant(lead), ctx.days);
        BindInput bind;
        bind.utc = facts.bindable ? facts.utc : QDateTime();
        bind.days = ctx.days;
        bind.occasions = ctx.occasions;
        bind.hasFix = lead.hasLocation;
        bind.lat = lead.lat;
        bind.lon = lead.lon;
        const BindResult day = bindDay(bind);
        p.dayDate = day.dayDate;
        p.occasionChips = day.occasionChips;
        props.append(p);
        if (offered) {
            for (const QString &id : g.memberIds)
                offered->append(byId.value(id));
        }
    }
    return props;
}
