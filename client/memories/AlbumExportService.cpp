#include "memories/AlbumExportService.h"

#include "JsonFileStore.h"
#include "RecordId.h"

#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMarginsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPen>
#include <QRectF>
#include <QSizeF>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kMinTargetLength = 10;
constexpr int kMaxTargetLength = 100;
constexpr int kPrintDpiFloor = 300;

QString mediaImagePathFor(const CaptureRecord &rec, const QString &mediaRoot)
{
    if (mediaRoot.isEmpty())
        return {};
    if (rec.kind == QLatin1String("video")) {
        return rec.poster.isEmpty() ? QString() : QDir(mediaRoot).filePath(rec.poster);
    }
    if (rec.kind == QLatin1String("photo")) {
        return rec.path.isEmpty() ? QString() : QDir(mediaRoot).filePath(rec.path);
    }
    return {};
}

QString sanitizeFileToken(const QString &raw)
{
    QString out;
    out.reserve(raw.size());
    for (const QChar ch : raw) {
        if (ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('-'))
            out.append(ch);
        else
            out.append(QLatin1Char('_'));
    }
    return out.isEmpty() ? QStringLiteral("item") : out;
}

QString escapeHtml(const QString &text)
{
    QString out = text;
    out.replace(QLatin1String("&"), QLatin1String("&amp;"));
    out.replace(QLatin1String("<"), QLatin1String("&lt;"));
    out.replace(QLatin1String(">"), QLatin1String("&gt;"));
    out.replace(QLatin1String("\""), QLatin1String("&quot;"));
    return out;
}

QString formatClipTrimNote(const ClipTrim &trim)
{
    const int s0 = qMax(0, trim.startMs) / 1000;
    const int s1 = qMax(0, trim.endMs) / 1000;
    return QStringLiteral("Trim %1s to %2s").arg(s0).arg(s1);
}

QJsonObject albumToJson(const AlbumRecord &album)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), album.id);
    obj.insert(QStringLiteral("title"), album.title);
    obj.insert(QStringLiteral("subtitle"), album.subtitle);
    obj.insert(QStringLiteral("audience"), album.audience);
    obj.insert(QStringLiteral("target_length"), album.targetLength);
    obj.insert(QStringLiteral("hero_capture_id"), album.heroCaptureId);
    obj.insert(QStringLiteral("web_revoked"), album.webRevoked);
    obj.insert(QStringLiteral("web_expires_at"), album.webExpiresAt);
    obj.insert(QStringLiteral("last_web_export_dir"), album.lastWebExportDir);

    QJsonArray items;
    for (const QString &id : album.itemIds)
        items.append(id);
    obj.insert(QStringLiteral("item_ids"), items);

    QJsonArray chapters;
    for (const AlbumChapter &ch : album.chapters) {
        QJsonObject c;
        c.insert(QStringLiteral("day_date"), ch.dayDate);
        c.insert(QStringLiteral("title"), ch.title);
        c.insert(QStringLiteral("narrative"), ch.narrative);
        chapters.append(c);
    }
    obj.insert(QStringLiteral("chapters"), chapters);

    QJsonObject trims;
    QStringList trimKeys = album.clipTrims.keys();
    trimKeys.sort();
    for (const QString &k : trimKeys) {
        const ClipTrim &t = album.clipTrims.value(k);
        QJsonObject to;
        to.insert(QStringLiteral("start_ms"), t.startMs);
        to.insert(QStringLiteral("end_ms"), t.endMs);
        trims.insert(k, to);
    }
    obj.insert(QStringLiteral("clip_trims"), trims);
    return obj;
}

AlbumRecord albumFromJson(const QJsonObject &obj)
{
    AlbumRecord album;
    album.id = obj.value(QStringLiteral("id")).toString();
    album.title = obj.value(QStringLiteral("title")).toString();
    album.subtitle = obj.value(QStringLiteral("subtitle")).toString();
    album.audience = obj.value(QStringLiteral("audience")).toString();
    album.targetLength = std::clamp(obj.value(QStringLiteral("target_length")).toInt(30),
                                    kMinTargetLength, kMaxTargetLength);
    album.heroCaptureId = obj.value(QStringLiteral("hero_capture_id")).toString();
    album.webRevoked = obj.value(QStringLiteral("web_revoked")).toBool(false);
    album.webExpiresAt = obj.value(QStringLiteral("web_expires_at")).toString();
    album.lastWebExportDir = obj.value(QStringLiteral("last_web_export_dir")).toString();

    for (const QJsonValue &v : obj.value(QStringLiteral("item_ids")).toArray()) {
        const QString id = v.toString();
        if (!id.isEmpty())
            album.itemIds.append(id);
    }
    for (const QJsonValue &v : obj.value(QStringLiteral("chapters")).toArray()) {
        if (!v.isObject())
            continue;
        const QJsonObject co = v.toObject();
        AlbumChapter ch;
        ch.dayDate = co.value(QStringLiteral("day_date")).toString();
        ch.title = co.value(QStringLiteral("title")).toString();
        ch.narrative = co.value(QStringLiteral("narrative")).toString();
        album.chapters.append(ch);
    }
    const QJsonObject trims = obj.value(QStringLiteral("clip_trims")).toObject();
    for (auto it = trims.begin(); it != trims.end(); ++it) {
        if (!it.value().isObject())
            continue;
        const QJsonObject to = it.value().toObject();
        ClipTrim t;
        t.startMs = to.value(QStringLiteral("start_ms")).toInt();
        t.endMs = to.value(QStringLiteral("end_ms")).toInt();
        if (t.endMs > t.startMs && t.startMs >= 0)
            album.clipTrims.insert(it.key(), t);
    }
    return album;
}

void drawFittedImage(QPainter &painter, const QImage &image, const QRectF &box)
{
    if (image.isNull() || box.width() <= 0 || box.height() <= 0) {
        painter.save();
        painter.setPen(QPen(QColor(180, 172, 160), 2.0));
        painter.setBrush(QColor(242, 238, 230));
        painter.drawRect(box);
        painter.restore();
        return;
    }
    const double scale = std::min(box.width() / double(image.width()),
                                  box.height() / double(image.height()));
    const double w = double(image.width()) * scale;
    const double h = double(image.height()) * scale;
    const QRectF target(box.left() + (box.width() - w) * 0.5,
                        box.top() + (box.height() - h) * 0.5,
                        w, h);
    painter.drawImage(target, image);
}

bool renderAlbumPdf(const AlbumRecord &album,
                    const PrintVendorProfile &profile,
                    const QString &outputPdfPath,
                    const CaptureRecord &heroRecord,
                    const QVector<CaptureRecord> &items,
                    const QString &mediaRoot,
                    const QStringList &numberedLabels = {})
{
    const QFileInfo outInfo(outputPdfPath);
    const QString parentDir = outInfo.absolutePath();
    if (!QDir(parentDir).exists() && !QDir().mkpath(parentDir))
        return false;

    const double fullWIn = profile.trimWidthIn + 2.0 * profile.bleedIn;
    const double fullHIn = profile.trimHeightIn + 2.0 * profile.bleedIn;

    QPdfWriter pdf(outputPdfPath);
    pdf.setTitle(album.title);
    pdf.setResolution(kPrintDpiFloor);
    const QPageSize pageSize(QSizeF(qMin(fullWIn, fullHIn), qMax(fullWIn, fullHIn)),
                             QPageSize::Inch);
    const QPageLayout layout(pageSize,
                             QPageLayout::Landscape,
                             QMarginsF(0.0, 0.0, 0.0, 0.0),
                             QPageLayout::Inch);
    pdf.setPageLayout(layout);

    QPainter painter(&pdf);
    if (!painter.isActive())
        return false;

    const QRectF vp = painter.viewport();
    const double pxPerIn = vp.width() / fullWIn;
    const double safeMargin = (profile.bleedIn + 0.5) * pxPerIn;
    const QRectF safeRect = vp.adjusted(safeMargin, safeMargin, -safeMargin, -safeMargin);

    const QColor paperColor(250, 247, 240);
    const QColor inkColor(31, 35, 42);
    const QColor mutedColor(98, 102, 110);

    // Cover page
    painter.fillRect(vp, paperColor);
    QFont titleFont(QStringLiteral("Georgia"));
    titleFont.setPixelSize(qMax(36, int(std::round(0.38 * pxPerIn))));
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(inkColor);

    const double titleH = 0.65 * pxPerIn;
    painter.drawText(QRectF(safeRect.left(), safeRect.top(), safeRect.width(), titleH),
                     Qt::AlignHCenter | Qt::AlignVCenter | Qt::TextWordWrap,
                     album.title.isEmpty() ? QStringLiteral("Trip Album") : album.title);

    QFont subFont(QStringLiteral("Arial"));
    subFont.setPixelSize(qMax(20, int(std::round(0.18 * pxPerIn))));
    painter.setFont(subFont);
    painter.setPen(mutedColor);

    const QString coverSub = album.subtitle.isEmpty()
        ? (profile.displayName + QStringLiteral(" \u00B7 ") + album.audience)
        : (album.subtitle + QStringLiteral(" \u00B7 ") + profile.displayName);
    const double subH = 0.35 * pxPerIn;
    painter.drawText(QRectF(safeRect.left(), safeRect.top() + titleH, safeRect.width(), subH),
                     Qt::AlignHCenter | Qt::AlignTop,
                     coverSub);

    const QRectF heroBox(safeRect.left(),
                         safeRect.top() + titleH + subH + 0.2 * pxPerIn,
                         safeRect.width(),
                         qMax(1.0 * pxPerIn, safeRect.height() - titleH - subH - 0.3 * pxPerIn));
    QImage heroImg;
    const QString heroAbs = mediaImagePathFor(heroRecord, mediaRoot);
    if (!heroAbs.isEmpty())
        heroImg.load(heroAbs);
    drawFittedImage(painter, heroImg, heroBox);

    // Group items by chapter day order, preserving album item order within each chapter.
    QHash<QString, AlbumChapter> chapterByDay;
    QStringList dayOrder;
    for (const AlbumChapter &ch : album.chapters) {
        if (!ch.dayDate.isEmpty() && !chapterByDay.contains(ch.dayDate)) {
            chapterByDay.insert(ch.dayDate, ch);
            dayOrder.append(ch.dayDate);
        }
    }
    for (const CaptureRecord &rec : items) {
        const QString d = rec.dayDate.isEmpty() ? QStringLiteral("undated") : rec.dayDate;
        if (!dayOrder.contains(d)) {
            dayOrder.append(d);
            AlbumChapter fallback;
            fallback.dayDate = d;
            fallback.title = rec.placeName.isEmpty() ? d : rec.placeName;
            chapterByDay.insert(d, fallback);
        }
    }

    QFont chapterFont = titleFont;
    chapterFont.setPixelSize(qMax(28, int(std::round(0.28 * pxPerIn))));
    QFont bodyFont = subFont;
    bodyFont.setPixelSize(qMax(16, int(std::round(0.14 * pxPerIn))));

    int globalItemIdx = 0;
    for (const QString &dayKey : dayOrder) {
        QVector<CaptureRecord> dayItems;
        QStringList dayFileLabels;
        for (int i = 0; i < items.size(); ++i) {
            const CaptureRecord &rec = items.at(i);
            const QString recDay = rec.dayDate.isEmpty() ? QStringLiteral("undated") : rec.dayDate;
            if (recDay == dayKey) {
                dayItems.append(rec);
                dayFileLabels.append(i < numberedLabels.size() ? numberedLabels.at(i) : QString());
            }
        }
        const AlbumChapter ch = chapterByDay.value(dayKey);
        if (dayItems.isEmpty() && ch.narrative.trimmed().isEmpty())
            continue;

        if (dayItems.isEmpty()) {
            pdf.newPage();
            painter.fillRect(vp, paperColor);
            painter.setFont(chapterFont);
            painter.setPen(inkColor);
            painter.drawText(QRectF(safeRect.left(), safeRect.top(), safeRect.width(), 0.5 * pxPerIn),
                             Qt::AlignLeft | Qt::AlignVCenter,
                             ch.title.isEmpty() ? ch.dayDate : ch.title);
            painter.setFont(bodyFont);
            painter.setPen(mutedColor);
            painter.drawText(QRectF(safeRect.left(),
                                    safeRect.top() + 0.6 * pxPerIn,
                                    safeRect.width(),
                                    safeRect.height() - 0.6 * pxPerIn),
                             Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                             ch.narrative);
            continue;
        }

        for (int i = 0; i < dayItems.size(); ++i) {
            pdf.newPage();
            painter.fillRect(vp, paperColor);

            double topY = safeRect.top();
            if (i == 0) {
                painter.setFont(chapterFont);
                painter.setPen(inkColor);
                const QString heading = ch.title.isEmpty() ? ch.dayDate : ch.title;
                painter.drawText(QRectF(safeRect.left(), topY, safeRect.width(), 0.45 * pxPerIn),
                                 Qt::AlignLeft | Qt::AlignVCenter,
                                 heading);
                topY += 0.5 * pxPerIn;

                if (!ch.narrative.trimmed().isEmpty()) {
                    painter.setFont(bodyFont);
                    painter.setPen(mutedColor);
                    const double narH = 0.65 * pxPerIn;
                    painter.drawText(QRectF(safeRect.left(), topY, safeRect.width(), narH),
                                     Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
                                     ch.narrative.trimmed());
                    topY += narH + 0.12 * pxPerIn;
                }
            }

            const CaptureRecord &rec = dayItems.at(i);
            const double captionH = 0.45 * pxPerIn;
            const QRectF imgBox(safeRect.left(),
                                topY,
                                safeRect.width(),
                                qMax(1.0 * pxPerIn, safeRect.bottom() - topY - captionH));
            QImage itemImg;
            const QString itemAbs = mediaImagePathFor(rec, mediaRoot);
            if (!itemAbs.isEmpty())
                itemImg.load(itemAbs);
            drawFittedImage(painter, itemImg, imgBox);

            QStringList captionParts;
            if (!dayFileLabels.at(i).isEmpty())
                captionParts.append(dayFileLabels.at(i));
            if (!rec.caption.trimmed().isEmpty())
                captionParts.append(rec.caption.trimmed());
            else if (!rec.transcript.trimmed().isEmpty())
                captionParts.append(rec.transcript.trimmed());
            if (!rec.placeName.trimmed().isEmpty())
                captionParts.append(rec.placeName.trimmed());
            if (album.clipTrims.contains(rec.id))
                captionParts.append(formatClipTrimNote(album.clipTrims.value(rec.id)));

            painter.setFont(bodyFont);
            painter.setPen(inkColor);
            painter.drawText(QRectF(safeRect.left(),
                                    safeRect.bottom() - captionH + 0.08 * pxPerIn,
                                    safeRect.width(),
                                    captionH - 0.08 * pxPerIn),
                             Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                             captionParts.join(QStringLiteral(" \u00B7 ")));
            ++globalItemIdx;
        }
    }
    Q_UNUSED(globalItemIdx);

    painter.end();
    QFile verifyFile(outputPdfPath);
    if (!verifyFile.open(QIODevice::ReadOnly))
        return false;
    return verifyFile.read(5) == QByteArrayLiteral("%PDF-");
}

} // namespace

AlbumExportService::AlbumExportService(const QString &storageRoot)
    : m_storageRoot(storageRoot)
{
}

void AlbumExportService::setStorageRoot(const QString &storageRoot)
{
    if (m_storageRoot == storageRoot)
        return;
    m_storageRoot = storageRoot;
    m_loaded = false;
    m_albums.clear();
}

QString AlbumExportService::filePath() const
{
    if (m_storageRoot.isEmpty())
        return {};
    return QDir(m_storageRoot).filePath(QStringLiteral("albums.json"));
}

bool AlbumExportService::isValidAudience(const QString &audience)
{
    return audience == QLatin1String("couple")
        || audience == QLatin1String("group")
        || audience == QLatin1String("public_safe");
}

bool AlbumExportService::isHeldBack(const CaptureRecord &rec)
{
    if (rec.screenState == QLatin1String("held_back"))
        return true;
    if (rec.screen.has_value() && rec.screen->outcome == ScreenOutcome::HeldBack)
        return true;
    return false;
}

bool AlbumExportService::isEligibleForAudience(const CaptureRecord &rec, const QString &audience)
{
    if (rec.id.isEmpty() || rec.reviewState == QLatin1String("trash"))
        return false;
    if (!isValidAudience(audience))
        return false;
    if (isHeldBack(rec))
        return false;

    if (audience == QLatin1String("couple"))
        return true;

    // group and public_safe require clean screening or explicit shared promotion.
    const bool cleanScreen = rec.screenState == QLatin1String("clean")
        || rec.screenState == QLatin1String("screened")
        || (rec.screen.has_value() && rec.screen->outcome == ScreenOutcome::Proposed);
    const bool promotedShared = rec.scopeKind == QLatin1String("group")
        || rec.scopeKind == QLatin1String("trip")
        || rec.scopeKind == QLatin1String("shared");
    return cleanScreen || promotedShared;
}

std::optional<PrintVendorProfile> AlbumExportService::printVendorProfile(const QString &vendorId)
{
    const QString v = vendorId.trimmed().toLower();
    if (v == QLatin1String("blurb_10x8")) {
        return PrintVendorProfile{
            QStringLiteral("blurb_10x8"),
            QStringLiteral("Blurb 10x8"),
            10.0,
            8.0,
            0.125,
            9.0,
            6.0,
        };
    }
    if (v == QLatin1String("lulu_11x85")) {
        return PrintVendorProfile{
            QStringLiteral("lulu_11x85"),
            QStringLiteral("Lulu 11x8.5"),
            11.0,
            8.5,
            0.0,
            9.5,
            6.5,
        };
    }
    if (v == QLatin1String("printique_10x8")) {
        return PrintVendorProfile{
            QStringLiteral("printique_10x8"),
            QStringLiteral("Printique 10x8"),
            10.0,
            8.0,
            0.0,
            9.0,
            6.0,
        };
    }
    return std::nullopt;
}

bool AlbumExportService::isEditorPackVendor(const QString &vendorId)
{
    const QString v = vendorId.trimmed().toLower();
    return v == QLatin1String("shutterfly")
        || v == QLatin1String("mixbook")
        || v == QLatin1String("artifact_uprising");
}

void AlbumExportService::ensureLoaded() const
{
    if (m_loaded)
        return;
    m_loaded = true;
    const QString path = filePath();
    if (path.isEmpty())
        return;

    QJsonObject root;
    if (!JsonFileStore::read(path, &root))
        return;
    for (const QJsonValue &v : root.value(QStringLiteral("albums")).toArray()) {
        if (!v.isObject())
            continue;
        const AlbumRecord rec = albumFromJson(v.toObject());
        if (!rec.id.isEmpty() && isValidAudience(rec.audience))
            m_albums.append(rec);
    }
}

bool AlbumExportService::persist() const
{
    const QString path = filePath();
    if (path.isEmpty())
        return true;
    QJsonArray arr;
    for (const AlbumRecord &album : m_albums)
        arr.append(albumToJson(album));
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("albums"), arr);
    return JsonFileStore::write(path, root);
}

int AlbumExportService::indexOfAlbum(const QString &albumId) const
{
    ensureLoaded();
    for (int i = 0; i < m_albums.size(); ++i) {
        if (m_albums.at(i).id == albumId)
            return i;
    }
    return -1;
}

QString AlbumExportService::createAlbum(const QString &title,
                                        const QString &audience,
                                        const QString &subtitle)
{
    ensureLoaded();
    const QString cleanTitle = title.trimmed();
    const QString cleanAudience = audience.trimmed();
    if (cleanTitle.isEmpty() || !isValidAudience(cleanAudience))
        return {};

    AlbumRecord rec;
    rec.id = newRecordId();
    rec.title = cleanTitle;
    rec.subtitle = subtitle.trimmed();
    rec.audience = cleanAudience;
    rec.targetLength = 30;
    m_albums.append(rec);
    persist();
    return rec.id;
}

bool AlbumExportService::updateAlbumMeta(const QString &albumId,
                                         const QString &title,
                                         const QString &subtitle)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0 || title.trimmed().isEmpty())
        return false;
    m_albums[at].title = title.trimmed();
    m_albums[at].subtitle = subtitle.trimmed();
    return persist();
}

bool AlbumExportService::deleteAlbum(const QString &albumId)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0)
        return false;
    m_albums.removeAt(at);
    return persist();
}

QVector<AlbumRecord> AlbumExportService::listAlbums() const
{
    ensureLoaded();
    return m_albums;
}

AlbumRecord AlbumExportService::getAlbum(const QString &albumId) const
{
    const int at = indexOfAlbum(albumId);
    return at < 0 ? AlbumRecord{} : m_albums.at(at);
}

QSet<QString> AlbumExportService::allLockedCaptureIds() const
{
    ensureLoaded();
    QSet<QString> out;
    for (const AlbumRecord &album : m_albums) {
        if (!album.heroCaptureId.isEmpty())
            out.insert(album.heroCaptureId);
        for (const QString &id : album.itemIds) {
            if (!id.isEmpty())
                out.insert(id);
        }
    }
    return out;
}

bool AlbumExportService::setTargetLength(const QString &albumId, int targetLength)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0)
        return false;
    m_albums[at].targetLength = std::clamp(targetLength, kMinTargetLength, kMaxTargetLength);
    return persist();
}

int AlbumExportService::autoPopulateAlbum(const QString &albumId,
                                          const CaptureIndex *index,
                                          const ITripRepository *repo,
                                          const JournalService *journals)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0 || !index)
        return 0;

    AlbumRecord &album = m_albums[at];
    QVector<CaptureRecord> pool;
    QSet<QString> seenSha;
    QVector<CaptureRecord> visible = index->listVisible();
    std::sort(visible.begin(), visible.end(), [](const CaptureRecord &a, const CaptureRecord &b) {
        if (a.bytes != b.bytes)
            return a.bytes > b.bytes;
        return a.id < b.id;
    });
    for (const CaptureRecord &rec : visible) {
        if (!isEligibleForAudience(rec, album.audience))
            continue;
        if (rec.kind != QLatin1String("photo") && rec.kind != QLatin1String("video"))
            continue;
        const QString sha = rec.sha256.trimmed();
        if (!sha.isEmpty() && seenSha.contains(sha))
            continue;
        if (!sha.isEmpty())
            seenSha.insert(sha);
        pool.append(rec);
    }

    // Group by day so every day gets coverage before filling deeper slots.
    QHash<QString, QVector<CaptureRecord>> byDay;
    for (const CaptureRecord &rec : pool) {
        const QString d = rec.dayDate.isEmpty() ? QStringLiteral("undated") : rec.dayDate;
        byDay[d].append(rec);
    }
    QStringList days = byDay.keys();
    days.sort();

    QVector<CaptureRecord> selected;
    int depth = 0;
    while (selected.size() < album.targetLength) {
        bool addedAny = false;
        for (const QString &d : days) {
            const QVector<CaptureRecord> &dayBucket = byDay.value(d);
            if (depth < dayBucket.size()) {
                selected.append(dayBucket.at(depth));
                addedAny = true;
                if (selected.size() >= album.targetLength)
                    break;
            }
        }
        if (!addedAny)
            break;
        ++depth;
    }

    std::sort(selected.begin(), selected.end(), [](const CaptureRecord &a, const CaptureRecord &b) {
        if (a.dayDate != b.dayDate)
            return a.dayDate < b.dayDate;
        const QString ta = a.shipAt.isEmpty() ? a.wallAt : a.shipAt;
        const QString tb = b.shipAt.isEmpty() ? b.wallAt : b.shipAt;
        if (ta != tb)
            return ta < tb;
        return a.id < b.id;
    });

    album.itemIds.clear();
    QSet<QString> includedDays;
    QString bestHero;
    qint64 bestHeroBytes = -1;
    for (const CaptureRecord &rec : selected) {
        album.itemIds.append(rec.id);
        if (!rec.dayDate.isEmpty())
            includedDays.insert(rec.dayDate);
        if (rec.kind == QLatin1String("photo") && rec.bytes > bestHeroBytes) {
            bestHeroBytes = rec.bytes;
            bestHero = rec.id;
        }
    }
    if (bestHero.isEmpty() && !album.itemIds.isEmpty())
        bestHero = album.itemIds.first();
    if (album.heroCaptureId.isEmpty()
        || !isEligibleForAudience(index->get(album.heroCaptureId), album.audience)) {
        album.heroCaptureId = bestHero;
    }

    QHash<QString, DayRow> repoDays;
    if (repo) {
        for (const DayRow &dr : repo->days()) {
            if (dr.date.isValid()) {
                const QString iso = dr.date.toString(Qt::ISODate);
                repoDays.insert(iso, dr);
                includedDays.insert(iso);
            }
        }
    }

    QHash<QString, AlbumChapter> existingChapters;
    for (const AlbumChapter &ch : album.chapters)
        existingChapters.insert(ch.dayDate, ch);

    QStringList sortedDays = includedDays.values();
    sortedDays.sort();
    album.chapters.clear();
    for (const QString &iso : sortedDays) {
        AlbumChapter ch = existingChapters.value(iso);
        ch.dayDate = iso;
        if (ch.title.trimmed().isEmpty()) {
            if (repoDays.contains(iso)) {
                const DayRow &dr = repoDays.value(iso);
                ch.title = !dr.portTitle.trimmed().isEmpty()
                    ? dr.portTitle.trimmed()
                    : (dr.portName.trimmed().isEmpty() ? iso : dr.portName.trimmed());
            } else {
                ch.title = iso;
            }
        }
        if (ch.narrative.trimmed().isEmpty() && journals) {
            const QString saved = journals->journalTextForDay(iso);
            ch.narrative = saved.isEmpty() ? journals->composeDraft(iso, repo, index) : saved;
        }
        album.chapters.append(ch);
    }

    persist();
    return album.itemIds.size();
}

bool AlbumExportService::addAlbumItem(const QString &albumId,
                                      const QString &captureId,
                                      const CaptureIndex *index)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0 || !index || captureId.trimmed().isEmpty())
        return false;
    const CaptureRecord rec = index->get(captureId.trimmed());
    if (!isEligibleForAudience(rec, m_albums.at(at).audience))
        return false;
    if (!m_albums.at(at).itemIds.contains(rec.id))
        m_albums[at].itemIds.append(rec.id);
    if (m_albums.at(at).heroCaptureId.isEmpty() && rec.kind == QLatin1String("photo"))
        m_albums[at].heroCaptureId = rec.id;
    return persist();
}

bool AlbumExportService::removeAlbumItem(const QString &albumId, const QString &captureId)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0)
        return false;
    const int removed = m_albums[at].itemIds.removeAll(captureId.trimmed());
    if (m_albums.at(at).heroCaptureId == captureId.trimmed()) {
        m_albums[at].heroCaptureId = m_albums.at(at).itemIds.isEmpty()
            ? QString()
            : m_albums.at(at).itemIds.first();
    }
    if (removed <= 0)
        return false;
    return persist();
}

bool AlbumExportService::moveAlbumItem(const QString &albumId, int fromIndex, int toIndex)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0)
        return false;
    QStringList &ids = m_albums[at].itemIds;
    if (fromIndex < 0 || fromIndex >= ids.size() || toIndex < 0 || toIndex >= ids.size())
        return false;
    if (fromIndex == toIndex)
        return true;
    ids.move(fromIndex, toIndex);
    return persist();
}

bool AlbumExportService::setHeroPhoto(const QString &albumId,
                                      const QString &captureId,
                                      const CaptureIndex *index)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0 || !index || captureId.trimmed().isEmpty())
        return false;
    const CaptureRecord rec = index->get(captureId.trimmed());
    if (!isEligibleForAudience(rec, m_albums.at(at).audience))
        return false;
    m_albums[at].heroCaptureId = rec.id;
    if (!m_albums.at(at).itemIds.contains(rec.id))
        m_albums[at].itemIds.prepend(rec.id);
    return persist();
}

bool AlbumExportService::updateChapter(const QString &albumId,
                                       const QString &dayDate,
                                       const QString &title,
                                       const QString &narrative)
{
    const int at = indexOfAlbum(albumId);
    const QString iso = dayDate.trimmed();
    if (at < 0 || iso.isEmpty())
        return false;

    for (AlbumChapter &ch : m_albums[at].chapters) {
        if (ch.dayDate == iso) {
            ch.title = title.trimmed();
            ch.narrative = narrative.trimmed();
            return persist();
        }
    }
    AlbumChapter added;
    added.dayDate = iso;
    added.title = title.trimmed();
    added.narrative = narrative.trimmed();
    m_albums[at].chapters.append(added);
    return persist();
}

bool AlbumExportService::setClipTrim(const QString &albumId,
                                     const QString &captureId,
                                     int startMs,
                                     int endMs,
                                     const CaptureIndex *index)
{
    const int at = indexOfAlbum(albumId);
    const QString cid = captureId.trimmed();
    if (at < 0 || cid.isEmpty() || startMs < 0 || endMs <= startMs)
        return false;

    int clampedEnd = endMs;
    if (index) {
        const CaptureRecord rec = index->get(cid);
        if (!rec.id.isEmpty() && rec.durationMs > 0 && clampedEnd > rec.durationMs)
            clampedEnd = rec.durationMs;
    }
    if (clampedEnd <= startMs)
        return false;

    m_albums[at].clipTrims.insert(cid, ClipTrim{startMs, clampedEnd});
    return persist();
}

QVector<CaptureRecord> AlbumExportService::eligibleOrderedItems(const AlbumRecord &album,
                                                                const CaptureIndex *index) const
{
    QVector<CaptureRecord> out;
    if (!index)
        return out;
    for (const QString &id : album.itemIds) {
        const CaptureRecord rec = index->get(id);
        if (isEligibleForAudience(rec, album.audience))
            out.append(rec);
    }
    return out;
}

QVector<LowDpiWarning> AlbumExportService::lowDpiWarnings(const QString &albumId,
                                                          const QString &vendorId,
                                                          const CaptureIndex *index) const
{
    QVector<LowDpiWarning> warnings;
    const int at = indexOfAlbum(albumId);
    const std::optional<PrintVendorProfile> profile = printVendorProfile(vendorId);
    if (at < 0 || !profile.has_value() || !index)
        return warnings;

    const AlbumRecord &album = m_albums.at(at);
    const QString mediaRoot = index->mediaRoot();
    QSet<QString> checked;

    auto inspectRecord = [&](const CaptureRecord &rec) {
        if (rec.id.isEmpty() || checked.contains(rec.id))
            return;
        if (!isEligibleForAudience(rec, album.audience))
            return;
        if (rec.kind != QLatin1String("photo") && rec.kind != QLatin1String("video"))
            return;
        checked.insert(rec.id);

        const QString imgAbs = mediaImagePathFor(rec, mediaRoot);
        QImageReader reader(imgAbs);
        const QSize sz = imgAbs.isEmpty() ? QSize() : reader.size();
        if (!sz.isValid() || sz.width() <= 0 || sz.height() <= 0) {
            LowDpiWarning w;
            w.captureId = rec.id;
            w.message = QStringLiteral("%1 image unreadable or missing (below 300 DPI)").arg(rec.id);
            warnings.append(w);
            return;
        }
        const double scaleIn = std::min(profile->photoBoxWidthIn / double(sz.width()),
                                        profile->photoBoxHeightIn / double(sz.height()));
        const int dpi = scaleIn > 0.0 ? static_cast<int>(std::floor(1.0 / scaleIn + 0.5)) : 0;
        if (dpi < kPrintDpiFloor) {
            LowDpiWarning w;
            w.captureId = rec.id;
            w.pixelWidth = sz.width();
            w.pixelHeight = sz.height();
            w.effectiveDpi = dpi;
            w.message = QStringLiteral("%1 prints at %2 DPI on %3 (below 300 DPI)")
                .arg(rec.id)
                .arg(dpi)
                .arg(profile->displayName);
            warnings.append(w);
        }
    };

    if (!album.heroCaptureId.isEmpty())
        inspectRecord(index->get(album.heroCaptureId));
    for (const CaptureRecord &rec : eligibleOrderedItems(album, index))
        inspectRecord(rec);

    return warnings;
}

bool AlbumExportService::exportPrintPdf(const QString &albumId,
                                        const QString &vendorId,
                                        const QString &outputPdfPath,
                                        const CaptureIndex *index) const
{
    const int at = indexOfAlbum(albumId);
    const std::optional<PrintVendorProfile> profile = printVendorProfile(vendorId);
    if (at < 0 || !profile.has_value() || outputPdfPath.trimmed().isEmpty() || !index)
        return false;

    const AlbumRecord &album = m_albums.at(at);
    const QVector<CaptureRecord> items = eligibleOrderedItems(album, index);
    CaptureRecord hero;
    if (!album.heroCaptureId.isEmpty()) {
        const CaptureRecord candidate = index->get(album.heroCaptureId);
        if (isEligibleForAudience(candidate, album.audience))
            hero = candidate;
    }
    if (hero.id.isEmpty() && !items.isEmpty())
        hero = items.first();

    return renderAlbumPdf(album, *profile, outputPdfPath, hero, items, index->mediaRoot());
}

bool AlbumExportService::exportEditorPack(const QString &albumId,
                                          const QString &vendorId,
                                          const QString &outputDirPath,
                                          const CaptureIndex *index) const
{
    const int at = indexOfAlbum(albumId);
    if (at < 0 || !isEditorPackVendor(vendorId) || outputDirPath.trimmed().isEmpty() || !index)
        return false;

    QDir outDir(outputDirPath);
    if (!outDir.exists() && !QDir().mkpath(outputDirPath))
        return false;

    const AlbumRecord &album = m_albums.at(at);
    const QString mediaRoot = index->mediaRoot();
    const QVector<CaptureRecord> items = eligibleOrderedItems(album, index);

    CaptureRecord hero;
    if (!album.heroCaptureId.isEmpty()) {
        const CaptureRecord candidate = index->get(album.heroCaptureId);
        if (isEligibleForAudience(candidate, album.audience))
            hero = candidate;
    }
    if (hero.id.isEmpty()) {
        for (const CaptureRecord &rec : items) {
            if (rec.kind == QLatin1String("photo") || !rec.poster.isEmpty()) {
                hero = rec;
                break;
            }
        }
    }

    auto copyFullRes = [&](const CaptureRecord &rec, const QString &destFileName) -> bool {
        const QString srcAbs = mediaImagePathFor(rec, mediaRoot);
        if (srcAbs.isEmpty())
            return false;
        QFile src(srcAbs);
        if (!src.open(QIODevice::ReadOnly))
            return false;
        const QByteArray bytes = src.readAll();
        if (bytes.isEmpty())
            return false;
        return JsonFileStore::writeBytes(outDir.filePath(destFileName), bytes);
    };

    QStringList captionLines;
    captionLines.append(QStringLiteral("Album - ") + album.title);
    if (!album.subtitle.isEmpty())
        captionLines.append(QStringLiteral("Subtitle - ") + album.subtitle);
    captionLines.append(QStringLiteral("Editor Pack Vendor - ") + vendorId.trimmed().toLower());
    captionLines.append(QString());

    int seq = 1;
    QString heroWrittenId;
    if (!hero.id.isEmpty()) {
        const QString srcAbs = mediaImagePathFor(hero, mediaRoot);
        const QString ext = QFileInfo(srcAbs).suffix().isEmpty()
            ? QStringLiteral("jpg")
            : QFileInfo(srcAbs).suffix().toLower();
        const QString heroFileName = QStringLiteral("001_hero.") + ext;
        if (copyFullRes(hero, heroFileName)) {
            heroWrittenId = hero.id;
            ++seq;
            captionLines.append(heroFileName + QStringLiteral(" | Hero | ")
                                + hero.dayDate + QStringLiteral(" | ")
                                + (hero.caption.isEmpty() ? hero.placeName : hero.caption));
        }
    }

    QStringList itemFileLabels;
    itemFileLabels.reserve(items.size());
    for (const CaptureRecord &rec : items) {
        if (rec.id == heroWrittenId) {
            itemFileLabels.append(QStringLiteral("001_hero"));
            continue;
        }
        const QString srcAbs = mediaImagePathFor(rec, mediaRoot);
        const QString ext = QFileInfo(srcAbs).suffix().isEmpty()
            ? QStringLiteral("jpg")
            : QFileInfo(srcAbs).suffix().toLower();
        const QString numPrefix = QString::number(seq).rightJustified(3, QLatin1Char('0'));
        const QString destName = numPrefix + QLatin1Char('_')
            + sanitizeFileToken(rec.id) + QLatin1Char('.') + ext;
        if (copyFullRes(rec, destName)) {
            ++seq;
            itemFileLabels.append(destName);
            QString line = destName + QStringLiteral(" | ") + rec.dayDate;
            if (!rec.placeName.trimmed().isEmpty())
                line += QStringLiteral(" | ") + rec.placeName.trimmed();
            if (!rec.caption.trimmed().isEmpty())
                line += QStringLiteral(" | ") + rec.caption.trimmed();
            if (album.clipTrims.contains(rec.id))
                line += QStringLiteral(" | ") + formatClipTrimNote(album.clipTrims.value(rec.id));
            captionLines.append(line);
        } else {
            itemFileLabels.append(QString());
        }
    }

    if (!album.chapters.isEmpty()) {
        captionLines.append(QString());
        captionLines.append(QStringLiteral("Chapters"));
        for (const AlbumChapter &ch : album.chapters) {
            captionLines.append(ch.dayDate + QStringLiteral(" - ") + ch.title);
            if (!ch.narrative.trimmed().isEmpty())
                captionLines.append(QStringLiteral("  ") + ch.narrative.trimmed());
        }
    }

    const QByteArray captionsUtf8 = (captionLines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();
    if (!JsonFileStore::writeBytes(outDir.filePath(QStringLiteral("captions.txt")), captionsUtf8))
        return false;

    PrintVendorProfile layoutProfile;
    layoutProfile.id = vendorId.trimmed().toLower();
    layoutProfile.displayName = QStringLiteral("Editor Pack (") + layoutProfile.id + QLatin1Char(')');
    layoutProfile.trimWidthIn = 10.0;
    layoutProfile.trimHeightIn = 8.0;
    layoutProfile.bleedIn = 0.0;
    layoutProfile.photoBoxWidthIn = 9.0;
    layoutProfile.photoBoxHeightIn = 6.0;

    return renderAlbumPdf(album,
                          layoutProfile,
                          outDir.filePath(QStringLiteral("layout.pdf")),
                          hero,
                          items,
                          mediaRoot,
                          itemFileLabels);
}

bool AlbumExportService::exportWebAlbum(const QString &albumId,
                                        const QString &outputDirPath,
                                        int expiresDays,
                                        const CaptureIndex *index)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0 || outputDirPath.trimmed().isEmpty() || !index)
        return false;

    QDir outDir(outputDirPath);
    const QString mediaDirPath = outDir.filePath(QStringLiteral("media"));
    if (!QDir(mediaDirPath).exists() && !QDir().mkpath(mediaDirPath))
        return false;

    AlbumRecord &album = m_albums[at];
    album.webRevoked = false;
    album.webExpiresAt = QDateTime::currentDateTimeUtc()
                             .addDays(qMax(1, expiresDays))
                             .toString(Qt::ISODate);
    album.lastWebExportDir = outputDirPath;
    persist();

    const QString mediaRoot = index->mediaRoot();
    const QVector<CaptureRecord> items = eligibleOrderedItems(album, index);

    QJsonArray slidesJson;
    QStringList slideHtmlCards;
    int seq = 1;

    for (const CaptureRecord &rec : items) {
        const QString srcAbs = mediaImagePathFor(rec, mediaRoot);
        QString relMediaPath;
        if (!srcAbs.isEmpty()) {
            QFile src(srcAbs);
            if (src.open(QIODevice::ReadOnly)) {
                const QByteArray bytes = src.readAll();
                if (!bytes.isEmpty()) {
                    const QString ext = QFileInfo(srcAbs).suffix().isEmpty()
                        ? QStringLiteral("jpg")
                        : QFileInfo(srcAbs).suffix().toLower();
                    const QString fileName = QString::number(seq).rightJustified(3, QLatin1Char('0'))
                        + QLatin1Char('_') + sanitizeFileToken(rec.id)
                        + QLatin1Char('.') + ext;
                    if (JsonFileStore::writeBytes(QDir(mediaDirPath).filePath(fileName), bytes)) {
                        relMediaPath = QStringLiteral("./media/") + fileName;
                        ++seq;
                    }
                }
            }
        }

        QJsonObject slide;
        slide.insert(QStringLiteral("id"), rec.id);
        slide.insert(QStringLiteral("day_date"), rec.dayDate);
        slide.insert(QStringLiteral("place_name"), rec.placeName);
        slide.insert(QStringLiteral("caption"), rec.caption);
        slide.insert(QStringLiteral("media"), relMediaPath);
        if (album.clipTrims.contains(rec.id)) {
            const ClipTrim &tr = album.clipTrims.value(rec.id);
            slide.insert(QStringLiteral("trim_start_ms"), tr.startMs);
            slide.insert(QStringLiteral("trim_end_ms"), tr.endMs);
        }
        slidesJson.append(slide);

        QString card = QStringLiteral("<figure class=\"slide\">");
        if (!relMediaPath.isEmpty()) {
            card += QStringLiteral("<img src=\"") + escapeHtml(relMediaPath)
                + QStringLiteral("\" alt=\"") + escapeHtml(rec.caption)
                + QStringLiteral("\">");
        }
        card += QStringLiteral("<figcaption>")
            + escapeHtml(rec.dayDate)
            + (rec.placeName.isEmpty() ? QString() : (QStringLiteral(" \u00B7 ") + escapeHtml(rec.placeName)))
            + (rec.caption.isEmpty() ? QString() : (QStringLiteral(" \u2014 ") + escapeHtml(rec.caption)))
            + QStringLiteral("</figcaption></figure>");
        slideHtmlCards.append(card);
    }

    QJsonArray chaptersJson;
    QStringList chapterHtmlBlocks;
    for (const AlbumChapter &ch : album.chapters) {
        QJsonObject co;
        co.insert(QStringLiteral("day_date"), ch.dayDate);
        co.insert(QStringLiteral("title"), ch.title);
        co.insert(QStringLiteral("narrative"), ch.narrative);
        chaptersJson.append(co);

        chapterHtmlBlocks.append(
            QStringLiteral("<section class=\"chapter\"><h2>")
            + escapeHtml(ch.title.isEmpty() ? ch.dayDate : ch.title)
            + QStringLiteral("</h2><p>")
            + escapeHtml(ch.narrative)
            + QStringLiteral("</p></section>"));
    }

    QJsonObject manifest;
    manifest.insert(QStringLiteral("version"), 1);
    manifest.insert(QStringLiteral("album_id"), album.id);
    manifest.insert(QStringLiteral("title"), album.title);
    manifest.insert(QStringLiteral("subtitle"), album.subtitle);
    manifest.insert(QStringLiteral("audience"), album.audience);
    manifest.insert(QStringLiteral("revoked"), false);
    manifest.insert(QStringLiteral("expires_at"), album.webExpiresAt);
    manifest.insert(QStringLiteral("chapters"), chaptersJson);
    manifest.insert(QStringLiteral("slides"), slidesJson);
    if (!JsonFileStore::write(outDir.filePath(QStringLiteral("manifest.json")), manifest))
        return false;

    const QString html =
        QStringLiteral("<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n")
        + QStringLiteral("<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n")
        + QStringLiteral("<title>") + escapeHtml(album.title) + QStringLiteral("</title>\n")
        + QStringLiteral("<style>body{font-family:Georgia,serif;background:#faf7f0;color:#1f232a;margin:24px auto;max-width:920px;padding:0 16px;}"
                         "header{border-bottom:1px solid #d5cfc2;padding-bottom:16px;margin-bottom:24px;}"
                         ".controls{margin:16px 0;display:flex;gap:12px;}"
                         "button{padding:10px 18px;background:#1f3a5f;color:#faf7f0;border:0;border-radius:6px;cursor:pointer;}"
                         ".slide{margin:20px 0;padding:16px;background:#fffdf8;border:1px solid #dfd9cc;border-radius:8px;}"
                         ".slide img{max-width:100%;height:auto;display:block;margin:0 auto 12px;}</style>\n")
        + QStringLiteral("</head>\n<body>\n<header><h1>") + escapeHtml(album.title) + QStringLiteral("</h1>")
        + (album.subtitle.isEmpty() ? QString() : (QStringLiteral("<p>") + escapeHtml(album.subtitle) + QStringLiteral("</p>")))
        + QStringLiteral("<p data-expires=\"") + escapeHtml(album.webExpiresAt)
        + QStringLiteral("\">Expires ") + escapeHtml(album.webExpiresAt) + QStringLiteral("</p></header>\n")
        + QStringLiteral("<div class=\"controls\"><button type=\"button\" onclick=\"stepSlide(-1)\">Previous</button>"
                         "<button type=\"button\" onclick=\"stepSlide(1)\">Next</button></div>\n")
        + chapterHtmlBlocks.join(QLatin1Char('\n')) + QLatin1Char('\n')
        + QStringLiteral("<main id=\"slideshow\">\n")
        + slideHtmlCards.join(QLatin1Char('\n'))
        + QStringLiteral("\n</main>\n<script>"
                         "var cur=0;function syncSlides(){var s=document.querySelectorAll('.slide');"
                         "for(var i=0;i<s.length;++i){if(i===cur||s.length<=1){s[i].style.display='block';}else{s[i].style.display='none';}}}"
                         "function stepSlide(d){var s=document.querySelectorAll('.slide');if(!s.length)return;"
                         "cur=(cur+d+s.length)%s.length;syncSlides();}syncSlides();"
                         "</script>\n</body>\n</html>\n");

    return JsonFileStore::writeBytes(outDir.filePath(QStringLiteral("index.html")), html.toUtf8());
}

bool AlbumExportService::revokeWebAlbum(const QString &albumId)
{
    const int at = indexOfAlbum(albumId);
    if (at < 0)
        return false;

    AlbumRecord &album = m_albums[at];
    album.webRevoked = true;
    const QString exportedDir = album.lastWebExportDir;
    persist();

    if (!exportedDir.isEmpty() && QDir(exportedDir).exists()) {
        QDir outDir(exportedDir);
        QDir mediaDir(outDir.filePath(QStringLiteral("media")));
        if (mediaDir.exists()) {
            const QFileInfoList files = mediaDir.entryInfoList(QDir::Files);
            for (const QFileInfo &fi : files)
                QFile::remove(fi.absoluteFilePath());
        }
        QJsonObject revokedManifest;
        revokedManifest.insert(QStringLiteral("version"), 1);
        revokedManifest.insert(QStringLiteral("album_id"), album.id);
        revokedManifest.insert(QStringLiteral("revoked"), true);
        revokedManifest.insert(QStringLiteral("slides"), QJsonArray{});
        JsonFileStore::write(outDir.filePath(QStringLiteral("manifest.json")), revokedManifest);

        const QByteArray revokedHtml = QByteArrayLiteral(
            "<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\">"
            "<title>Revoked</title></head><body><h1>This shared album link has been revoked.</h1>"
            "</body></html>\n");
        JsonFileStore::writeBytes(outDir.filePath(QStringLiteral("index.html")), revokedHtml);
    }
    return true;
}
