#include "capture/DuplicateGrouper.h"

#include "capture/blockhash.h"

#include <QFileInfo>
#include <QImage>

#include <algorithm>
#include <cstdlib>

QByteArray blockHashFromRgba(const unsigned char *rgba, int width, int height)
{
    if (!rgba || width < 16 || height < 16)
        return QByteArray(32, char(0));
    int *bits = nullptr;
    blockhash(16, const_cast<unsigned char *>(rgba), width, height, &bits);
    QByteArray hash(32, char(0));
    if (bits) {
        for (int i = 0; i < 256; ++i) {
            if (bits[i])
                hash[i / 8] = char(uchar(hash.at(i / 8)) | uchar(1u << (i % 8)));
        }
        free(bits);
    }
    return hash;
}

int hammingDistance(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != 32 || b.size() != 32)
        return 256;
    int n = 0;
    for (int i = 0; i < 32; ++i) {
        unsigned v = uchar(a.at(i)) ^ uchar(b.at(i));
        while (v) {
            n += int(v & 1u);
            v >>= 1;
        }
    }
    return n;
}

namespace {

/// Brief 15 section 4, measured by W1 on 2026-09-03 over 84 pairs inside the 3 s window,
/// 74 of them near-duplicates by a reference judgement and 10 of them not. The near
/// duplicates ran from 0 to 145 bits apart; the closest unrelated pair sat at 68. 64 is the
/// largest limit that grouped no unrelated pair, and it more than halves the 26 misses the
/// scaled 24/40 pair produced. 92 scores higher on raw accuracy and was not taken: a wrong
/// grouping demotes a photograph the traveler wanted, and section 6's asymmetry spends taps
/// rather than prominence.
const int kMaxHammingDistance = 64;

QByteArray hashOf(const HashFrame &frame, GroupDecodeStats *stats)
{
    if (frame.hash.size() == 32)
        return frame.hash;
    if (stats)
        ++stats->thumbnailDecodes;
    const QImage img = QImage::fromData(frame.thumbnail);
    if (img.isNull())
        return QByteArray(32, char(0));
    const QImage rgba = img.convertToFormat(QImage::Format_RGBA8888);
    return blockHashFromRgba(rgba.constBits(), rgba.width(), rgba.height());
}

bool within3s(const QDateTime &a, const QDateTime &b)
{
    if (!a.isValid() || !b.isValid())
        return false;
    return qAbs(a.msecsTo(b)) <= 3000;
}

} // namespace

QVector<DuplicateGroup> groupDuplicates(const QVector<HashFrame> &frames,
                                        GroupDecodeStats *stats)
{
    const int n = frames.size();
    QVector<DuplicateGroup> out;
    if (n == 0)
        return out;

    QVector<QByteArray> hashes(n);
    for (int i = 0; i < n; ++i)
        hashes[i] = hashOf(frames.at(i), stats);

    QVector<int> uf(n);
    for (int i = 0; i < n; ++i)
        uf[i] = i;
    auto find = [&](int x) {
        while (uf[x] != x)
            x = uf[x] = uf[uf[x]];
        return x;
    };
    auto join = [&](int a, int b) {
        a = find(a);
        b = find(b);
        if (a != b)
            uf[b] = a;
    };

    for (int i = 0; i < n; ++i) {
        if (frames.at(i).isVideo)
            continue; // hash is one still; bursts of clips do not occur
        for (int j = i + 1; j < n; ++j) {
            if (frames.at(j).isVideo)
                continue; // hash is one still; bursts of clips do not occur
            if (!within3s(frames.at(i).instant, frames.at(j).instant))
                continue;
            // A shared filename stem used to relax this limit. W1 measured the relaxation
            // firing on 62 of 84 pairs -- chopping the trailing digits off
            // PXL_20220424_010422167 leaves PXL_20220424_, which every frame from one day
            // shares -- while missing the .MP motion photos it was written to catch. One
            // limit now.
            if (hammingDistance(hashes.at(i), hashes.at(j)) <= kMaxHammingDistance)
                join(i, j);
        }
    }

    QVector<QVector<int>> buckets(n);
    for (int i = 0; i < n; ++i)
        buckets[find(i)].append(i);
    for (int i = 0; i < n; ++i) {
        if (buckets.at(i).isEmpty())
            continue;
        QVector<int> members = buckets.at(i);
        std::sort(members.begin(), members.end(), [&](int a, int b) {
            return frames.at(a).instant < frames.at(b).instant;
        });
        DuplicateGroup g;
        for (int idx : members)
            g.ids.append(frames.at(idx).id);
        g.suggestedId = g.ids.isEmpty() ? QString() : g.ids.last();
        out.append(g);
    }
    return out;
}
