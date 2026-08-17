#include "DuplicateGrouper.h"

#include "blockhash.h"

#include <QImage>
#include <QSet>
#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace {

const int kHammingJoin = 24;
const int kHammingPrefix = 40;
const qint64 kMaxGapMs = 3000;

QByteArray packBits(const int *bits, int n)
{
    QByteArray out((n + 7) / 8, char(0));
    for (int i = 0; i < n; ++i) {
        if (bits[i])
            out[i / 8] = char(uchar(out[i / 8]) | (1 << (7 - (i % 8))));
    }
    return out;
}

QString stemPrefix(const QString &name)
{
    QString base = name;
    const int slash = base.lastIndexOf(QLatin1Char('/'));
    if (slash >= 0)
        base = base.mid(slash + 1);
    const int dot = base.lastIndexOf(QLatin1Char('.'));
    if (dot > 0)
        base = base.left(dot);
    int i = base.size();
    while (i > 0 && base.at(i - 1).isDigit())
        --i;
    return base.left(i);
}

int findRoot(QVector<int> &parent, int i)
{
    while (parent[i] != i) {
        parent[i] = parent[parent[i]];
        i = parent[i];
    }
    return i;
}

void unite(QVector<int> &parent, int a, int b)
{
    a = findRoot(parent, a);
    b = findRoot(parent, b);
    if (a != b)
        parent[b] = a;
}

} // namespace

int DuplicateGrouper::hamming(const QByteArray &a, const QByteArray &b)
{
    const int n = qMin(a.size(), b.size());
    int d = 0;
    for (int i = 0; i < n; ++i)
        d += qPopulationCount(uchar(a.at(i) ^ b.at(i)));
    d += 8 * qAbs(a.size() - b.size());
    return d;
}

QByteArray DuplicateGrouper::hashThumbnail(const QByteArray &encoded)
{
    if (encoded.isEmpty())
        return {};
    const QImage img = QImage::fromData(encoded);
    if (img.isNull())
        return {};
    QImage sized = img;
    if (sized.width() < 16 || sized.height() < 16 || (sized.width() % 16) != 0
        || (sized.height() % 16) != 0) {
        sized = sized.scaled(64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    const QImage rgba = sized.convertToFormat(QImage::Format_RGBA8888);
    QByteArray packed;
    packed.resize(rgba.width() * rgba.height() * 4);
    for (int y = 0; y < rgba.height(); ++y) {
        memcpy(packed.data() + y * rgba.width() * 4, rgba.constScanLine(y),
               size_t(rgba.width() * 4));
    }
    int *bits = nullptr;
    blockhash(16, reinterpret_cast<unsigned char *>(packed.data()), rgba.width(),
              rgba.height(), &bits);
    const QByteArray out = packBits(bits, 256);
    free(bits);
    return out;
}

bool DuplicateGrouper::prefixMatch(const QString &a, const QString &b)
{
    const QString pa = stemPrefix(a);
    const QString pb = stemPrefix(b);
    return pa.size() >= 2 && pa == pb;
}

QVector<DuplicateGroup> DuplicateGrouper::group(const QVector<GroupableFrame> &frames) const
{
    const int n = frames.size();
    QVector<QByteArray> hashes(n);
    for (int i = 0; i < n; ++i) {
        if (!frames.at(i).hashBits.isEmpty())
            hashes[i] = frames.at(i).hashBits;
        else
            hashes[i] = hashThumbnail(frames.at(i).thumbnail);
    }
    QVector<int> parent(n);
    for (int i = 0; i < n; ++i)
        parent[i] = i;
    for (int i = 0; i < n; ++i) {
        if (frames.at(i).isVideo)
            continue;
        for (int j = i + 1; j < n; ++j) {
            if (frames.at(j).isVideo)
                continue;
            if (!frames.at(i).instant.isValid() || !frames.at(j).instant.isValid())
                continue;
            if (qAbs(frames.at(i).instant.msecsTo(frames.at(j).instant)) > kMaxGapMs)
                continue;
            const int dist = hamming(hashes.at(i), hashes.at(j));
            const int limit =
                prefixMatch(frames.at(i).filename, frames.at(j).filename) ? kHammingPrefix
                                                                          : kHammingJoin;
            if (dist <= limit)
                unite(parent, i, j);
        }
    }
    QHash<int, QVector<int>> buckets;
    for (int i = 0; i < n; ++i)
        buckets[findRoot(parent, i)].append(i);
    QVector<DuplicateGroup> out;
    for (auto it = buckets.begin(); it != buckets.end(); ++it) {
        QVector<int> idxs = it.value();
        std::sort(idxs.begin(), idxs.end(), [&](int a, int b) {
            return frames.at(a).instant < frames.at(b).instant;
        });
        DuplicateGroup g;
        for (int i : idxs)
            g.memberIds.append(frames.at(i).id);
        out.append(g);
    }
    std::sort(out.begin(), out.end(), [](const DuplicateGroup &a, const DuplicateGroup &b) {
        return a.memberIds.value(0) < b.memberIds.value(0);
    });
    return out;
}
