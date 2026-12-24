#include "prepare/WardrobeService.h"

#include "AppPaths.h"
#include "JsonFileStore.h"
#include "RecordId.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>

#include <algorithm>
#include <cmath>

QJsonObject WardrobeItem::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("name"), name);
    obj.insert(QStringLiteral("category"), category);
    obj.insert(QStringLiteral("formality"), formality);
    obj.insert(QStringLiteral("warmth"), warmth);
    obj.insert(QStringLiteral("color"), color);
    obj.insert(QStringLiteral("weightKg"), weightKg);
    obj.insert(QStringLiteral("photoPath"), photoPath);
    obj.insert(QStringLiteral("locked"), locked);
    obj.insert(QStringLiteral("privateCoupleOnly"), privateCoupleOnly);
    obj.insert(QStringLiteral("privateNotes"), privateNotes);
    return obj;
}

WardrobeItem WardrobeItem::fromJson(const QJsonObject &obj)
{
    WardrobeItem item;
    item.id = obj.value(QStringLiteral("id")).toString().trimmed();
    item.name = obj.value(QStringLiteral("name")).toString().trimmed();
    item.category = obj.value(QStringLiteral("category")).toString(QStringLiteral("top")).trimmed().toLower();
    item.formality = obj.value(QStringLiteral("formality")).toString(QStringLiteral("casual")).trimmed().toLower();
    item.warmth = obj.value(QStringLiteral("warmth")).toString(QStringLiteral("mild")).trimmed().toLower();
    item.color = obj.value(QStringLiteral("color")).toString().trimmed();
    item.weightKg = qMax(0.05, obj.value(QStringLiteral("weightKg")).toDouble(0.35));
    item.photoPath = obj.value(QStringLiteral("photoPath")).toString().trimmed();
    item.locked = obj.value(QStringLiteral("locked")).toBool(false);
    item.privateCoupleOnly = obj.value(QStringLiteral("privateCoupleOnly")).toBool(false);
    item.privateNotes = obj.value(QStringLiteral("privateNotes")).toString().trimmed();
    return item;
}

QJsonObject WardrobeOutfit::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("dayIso"), dayIso);
    obj.insert(QStringLiteral("occasionLabel"), occasionLabel);
    QJsonArray ids;
    for (const QString &itemId : itemIds)
        ids.append(itemId);
    obj.insert(QStringLiteral("itemIds"), ids);
    return obj;
}

WardrobeOutfit WardrobeOutfit::fromJson(const QJsonObject &obj)
{
    WardrobeOutfit out;
    out.id = obj.value(QStringLiteral("id")).toString().trimmed();
    out.dayIso = obj.value(QStringLiteral("dayIso")).toString().trimmed();
    out.occasionLabel = obj.value(QStringLiteral("occasionLabel")).toString().trimmed();
    for (const QJsonValue &v : obj.value(QStringLiteral("itemIds")).toArray()) {
        const QString s = v.toString().trimmed();
        if (!s.isEmpty())
            out.itemIds.append(s);
    }
    return out;
}

QJsonObject WardrobeTryOnRow::toJson() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("jobId"), jobId);
    obj.insert(QStringLiteral("itemId"), itemId);
    obj.insert(QStringLiteral("itemName"), itemName);
    obj.insert(QStringLiteral("status"), status);
    obj.insert(QStringLiteral("statusLine"), statusLine);
    obj.insert(QStringLiteral("consentGranted"), consentGranted);
    return obj;
}

WardrobeTryOnRow WardrobeTryOnRow::fromJson(const QJsonObject &obj)
{
    WardrobeTryOnRow row;
    row.jobId = obj.value(QStringLiteral("jobId")).toString().trimmed();
    row.itemId = obj.value(QStringLiteral("itemId")).toString().trimmed();
    row.itemName = obj.value(QStringLiteral("itemName")).toString().trimmed();
    row.status = obj.value(QStringLiteral("status")).toString(QStringLiteral("queued"));
    row.statusLine = obj.value(QStringLiteral("statusLine")).toString();
    row.consentGranted = obj.value(QStringLiteral("consentGranted")).toBool(false);
    return row;
}

WardrobeService::WardrobeService(QObject *parent)
    : QObject(parent)
{
}

WardrobeService::WardrobeService(const QString &storagePath, QObject *parent)
    : QObject(parent)
    , m_storagePath(storagePath.trimmed())
{
    if (!m_storagePath.isEmpty())
        loadFromDisk();
}

QString WardrobeService::defaultStoragePath()
{
    return AppPaths::appData() + QStringLiteral("/wardrobe_store.json");
}

void WardrobeService::setStoragePath(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (m_storagePath == trimmed)
        return;
    m_storagePath = trimmed;
    loadFromDisk();
    emit wardrobeChanged();
}

QString WardrobeService::normalizeFormality(const QString &formality)
{
    const QString f = formality.trimmed().toLower();
    if (f == QLatin1String("smart") || f == QLatin1String("formal"))
        return f;
    return QStringLiteral("casual");
}

QString WardrobeService::normalizeWarmth(const QString &warmth)
{
    const QString w = warmth.trimmed().toLower();
    if (w == QLatin1String("cool") || w == QLatin1String("warm"))
        return w;
    return QStringLiteral("mild");
}

QString WardrobeService::upsertItem(const WardrobeItem &item)
{
    if (item.name.trimmed().isEmpty())
        return {};

    WardrobeItem norm = item;
    if (norm.id.trimmed().isEmpty())
        norm.id = newPbRecordId();
    else
        norm.id = norm.id.trimmed();
    norm.name = norm.name.trimmed();
    norm.category = norm.category.trimmed().isEmpty()
        ? QStringLiteral("top")
        : norm.category.trimmed().toLower();
    norm.formality = normalizeFormality(norm.formality);
    norm.warmth = normalizeWarmth(norm.warmth);
    norm.color = norm.color.trimmed();
    norm.weightKg = norm.weightKg > 0.0 ? norm.weightKg : 0.35;
    norm.photoPath = norm.photoPath.trimmed();
    norm.privateNotes = norm.privateNotes.trimmed();
    if (!norm.privateNotes.isEmpty())
        norm.privateCoupleOnly = true;

    const int existing = indexOfItem(norm.id);
    if (existing >= 0)
        m_items[existing] = norm;
    else
        m_items.append(norm);

    saveToDisk();
    emit wardrobeChanged();
    return norm.id;
}

QString WardrobeService::addItem(const QString &name,
                                 const QString &category,
                                 const QString &formality,
                                 const QString &warmth,
                                 const QString &color,
                                 double weightKg,
                                 const QString &photoPath,
                                 bool locked,
                                 bool privateCoupleOnly,
                                 const QString &privateNotes)
{
    WardrobeItem item;
    item.name = name;
    item.category = category;
    item.formality = formality;
    item.warmth = warmth;
    item.color = color;
    item.weightKg = weightKg;
    item.photoPath = photoPath;
    item.locked = locked;
    item.privateCoupleOnly = privateCoupleOnly;
    item.privateNotes = privateNotes;
    return upsertItem(item);
}

bool WardrobeService::removeItem(const QString &id)
{
    const int idx = indexOfItem(id.trimmed());
    if (idx < 0)
        return false;
    const QString removedId = m_items.at(idx).id;
    m_items.removeAt(idx);
    m_itemScoreDeltas.remove(removedId);
    for (WardrobeOutfit &outfit : m_outfits)
        outfit.itemIds.removeAll(removedId);
    saveToDisk();
    emit wardrobeChanged();
    return true;
}

bool WardrobeService::setItemLocked(const QString &id, bool locked)
{
    const int idx = indexOfItem(id.trimmed());
    if (idx < 0)
        return false;
    if (m_items[idx].locked == locked)
        return true;
    m_items[idx].locked = locked;
    saveToDisk();
    emit wardrobeChanged();
    return true;
}

bool WardrobeService::isItemLocked(const QString &id) const
{
    const int idx = indexOfItem(id.trimmed());
    return idx >= 0 && m_items.at(idx).locked;
}

QString WardrobeService::humanizeStem(const QString &stem)
{
    QString out = stem;
    out.replace(QLatin1Char('_'), QLatin1Char(' '));
    out.replace(QLatin1Char('-'), QLatin1Char(' '));
    out = out.simplified();
    if (!out.isEmpty())
        out[0] = out[0].toUpper();
    return out;
}

int WardrobeService::importFolder(const QString &dirPath)
{
    const QDir dir(dirPath.trimmed());
    if (dirPath.trimmed().isEmpty() || !dir.exists())
        return 0;

    const QStringList filters = {
        QStringLiteral("*.jpg"),
        QStringLiteral("*.jpeg"),
        QStringLiteral("*.png"),
        QStringLiteral("*.webp")
    };
    const QFileInfoList files = dir.entryInfoList(filters, QDir::Files | QDir::Readable, QDir::Name);
    int imported = 0;

    for (const QFileInfo &fi : files) {
        const QString absPath = fi.absoluteFilePath();
        bool alreadyPresent = false;
        for (const WardrobeItem &existing : m_items) {
            if (existing.photoPath == absPath) {
                alreadyPresent = true;
                break;
            }
        }
        if (alreadyPresent)
            continue;

        const QString name = humanizeStem(fi.completeBaseName());
        if (name.isEmpty())
            continue;

        const QString lower = name.toLower();
        QString category = QStringLiteral("top");
        QString formality = QStringLiteral("casual");
        double weight = 0.30;
        if (lower.contains(QLatin1String("blazer")) || lower.contains(QLatin1String("suit"))
            || lower.contains(QLatin1String("gown")) || lower.contains(QLatin1String("tux"))) {
            category = QStringLiteral("formal");
            formality = QStringLiteral("formal");
            weight = 0.80;
        } else if (lower.contains(QLatin1String("dress")) || lower.contains(QLatin1String("polo"))
                   || lower.contains(QLatin1String("slacks"))) {
            category = QStringLiteral("dress");
            formality = QStringLiteral("smart");
            weight = 0.50;
        } else if (lower.contains(QLatin1String("coat")) || lower.contains(QLatin1String("jacket"))
                   || lower.contains(QLatin1String("shell"))) {
            category = QStringLiteral("outerwear");
            weight = 0.65;
        } else if (lower.contains(QLatin1String("shoe")) || lower.contains(QLatin1String("boot"))
                   || lower.contains(QLatin1String("sandal")) || lower.contains(QLatin1String("loafer"))) {
            category = QStringLiteral("shoes");
            weight = 0.85;
        }

        WardrobeItem item;
        item.id = newPbRecordId();
        item.name = name;
        item.category = category;
        item.formality = formality;
        item.warmth = QStringLiteral("mild");
        item.weightKg = weight;
        item.photoPath = absPath;
        m_items.append(item);
        ++imported;
    }

    if (imported > 0) {
        saveToDisk();
        emit wardrobeChanged();
    }
    return imported;
}

bool WardrobeService::assignOutfit(const QString &dayIso,
                                   const QString &occasionLabel,
                                   const QStringList &itemIds)
{
    const QString cleanDay = dayIso.trimmed();
    const QString cleanOcc = occasionLabel.trimmed();
    if (cleanDay.isEmpty() || cleanOcc.isEmpty())
        return false;

    QStringList validIds;
    for (const QString &rawId : itemIds) {
        const QString id = rawId.trimmed();
        if (!id.isEmpty() && indexOfItem(id) >= 0 && !validIds.contains(id))
            validIds.append(id);
    }

    for (int i = 0; i < m_outfits.size(); ++i) {
        if (m_outfits.at(i).dayIso == cleanDay && m_outfits.at(i).occasionLabel == cleanOcc) {
            for (const QString &existingId : m_outfits.at(i).itemIds) {
                if (isItemLocked(existingId) && !validIds.contains(existingId))
                    validIds.prepend(existingId);
            }
            m_outfits[i].itemIds = validIds;
            saveToDisk();
            emit wardrobeChanged();
            return true;
        }
    }

    WardrobeOutfit outfit;
    outfit.id = newPbRecordId();
    outfit.dayIso = cleanDay;
    outfit.occasionLabel = cleanOcc;
    outfit.itemIds = validIds;
    m_outfits.append(outfit);
    saveToDisk();
    emit wardrobeChanged();
    return true;
}

QStringList WardrobeService::recommendOutfit(const QString &dayIso,
                                             const QString &occasionLabel,
                                             const QString &targetFormality,
                                             const QString &targetWarmth) const
{
    const QString wantFormality = normalizeFormality(targetFormality);
    const QString wantWarmth = normalizeWarmth(targetWarmth);
    const WardrobeOutfit existing = outfitFor(dayIso, occasionLabel);

    QStringList chosen;
    for (const QString &id : existing.itemIds) {
        if (isItemLocked(id))
            chosen.append(id);
    }

    struct Scored {
        QString id;
        double score{0.0};
    };
    QVector<Scored> candidates;
    const QVector<WardrobeItem> pool = publicSafeItems();
    for (const WardrobeItem &item : pool) {
        if (chosen.contains(item.id))
            continue;
        double s = itemPreferenceWeight(item.id);
        if (item.formality == wantFormality)
            s += 2.0;
        if (item.warmth == wantWarmth)
            s += 1.5;
        if (item.locked)
            s += 1.0;
        candidates.append({item.id, s});
    }

    std::sort(candidates.begin(), candidates.end(), [](const Scored &a, const Scored &b) {
        if (std::abs(a.score - b.score) > 1e-6)
            return a.score > b.score;
        return a.id < b.id;
    });

    for (const Scored &c : candidates) {
        if (chosen.size() >= 3)
            break;
        chosen.append(c.id);
    }
    return chosen;
}

WardrobeOutfit WardrobeService::outfitFor(const QString &dayIso, const QString &occasionLabel) const
{
    const QString cleanDay = dayIso.trimmed();
    const QString cleanOcc = occasionLabel.trimmed();
    for (const WardrobeOutfit &o : m_outfits) {
        if (o.dayIso == cleanDay && o.occasionLabel == cleanOcc)
            return o;
    }
    return {};
}

bool WardrobeService::recordRejectReason(const QString &itemId, const QString &reason)
{
    const int idx = indexOfItem(itemId.trimmed());
    const QString r = reason.trimmed().toLower();
    if (idx < 0)
        return false;

    if (r == QLatin1String("too_warm")) {
        m_warmthBias -= 1.0;
        m_itemScoreDeltas[m_items.at(idx).id] -= 0.75;
    } else if (r == QLatin1String("too_formal")) {
        m_formalityBias -= 1.0;
        m_itemScoreDeltas[m_items.at(idx).id] -= 0.75;
    } else if (r == QLatin1String("uncomfortable")) {
        m_itemScoreDeltas[m_items.at(idx).id] -= 2.0;
    } else if (r == QLatin1String("save_for_later")) {
        m_itemScoreDeltas[m_items.at(idx).id] -= 0.25;
    } else {
        return false;
    }

    m_rejectCounts[r] = m_rejectCounts.value(r, 0) + 1;
    saveToDisk();
    emit wardrobeChanged();
    return true;
}

double WardrobeService::itemPreferenceWeight(const QString &itemId) const
{
    const int idx = indexOfItem(itemId.trimmed());
    if (idx < 0)
        return 0.0;
    const WardrobeItem &item = m_items.at(idx);
    double weight = 1.0 + m_itemScoreDeltas.value(item.id, 0.0);
    if (item.warmth == QLatin1String("warm"))
        weight += 0.25 * m_warmthBias;
    else if (item.warmth == QLatin1String("cool"))
        weight -= 0.25 * m_warmthBias;

    if (item.formality == QLatin1String("formal"))
        weight += 0.25 * m_formalityBias;
    else if (item.formality == QLatin1String("casual"))
        weight -= 0.25 * m_formalityBias;

    return weight;
}

int WardrobeService::rejectReasonCount(const QString &reason) const
{
    return m_rejectCounts.value(reason.trimmed().toLower(), 0);
}

QString WardrobeService::quotaSummaryLine() const
{
    int casual = 0;
    int smart = 0;
    int formal = 0;
    for (const WardrobeItem &item : publicSafeItems()) {
        if (item.formality == QLatin1String("formal"))
            ++formal;
        else if (item.formality == QLatin1String("smart"))
            ++smart;
        else
            ++casual;
    }

    QString gapHint;
    if (casual == 0)
        gapHint = QStringLiteral(" - add casual daywear");
    else if (smart == 0)
        gapHint = QStringLiteral(" - add smart evening piece");
    else if (formal == 0)
        gapHint = QStringLiteral(" - add 1 formal outfit");
    else
        gapHint = QStringLiteral(" - balanced");

    return QStringLiteral("Casual %1 ").arg(casual) + QChar(0x00B7)
        + QStringLiteral(" Smart %1 ").arg(smart) + QChar(0x00B7)
        + QStringLiteral(" Formal %1").arg(formal) + gapHint;
}

double WardrobeService::quotaFeasibilityRatio() const
{
    int casual = 0;
    int smart = 0;
    int formal = 0;
    for (const WardrobeItem &item : publicSafeItems()) {
        if (item.formality == QLatin1String("formal"))
            ++formal;
        else if (item.formality == QLatin1String("smart"))
            ++smart;
        else
            ++casual;
    }
    int coveredTiers = (casual > 0 ? 1 : 0) + (smart > 0 ? 1 : 0) + (formal > 0 ? 1 : 0);
    return static_cast<double>(coveredTiers) / 3.0;
}

bool WardrobeService::requestTryOn(const QString &itemId, bool consentGranted)
{
    const int idx = indexOfItem(itemId.trimmed());
    if (idx < 0) {
        m_tryOnRefusalLine = QStringLiteral("Select a wardrobe item first.");
        emit wardrobeChanged();
        return false;
    }
    if (!consentGranted) {
        m_tryOnRefusalLine = QStringLiteral("Likeness consent is required before queueing try-on.");
        emit wardrobeChanged();
        return false;
    }

    m_tryOnRefusalLine.clear();
    const WardrobeItem &item = m_items.at(idx);
    for (int i = 0; i < m_tryOnRows.size(); ++i) {
        if (m_tryOnRows.at(i).itemId == item.id) {
            m_tryOnRows[i].status = QStringLiteral("queued");
            m_tryOnRows[i].statusLine = QStringLiteral("Queued. Runs when dad2023 is awake.");
            m_tryOnRows[i].consentGranted = true;
            saveToDisk();
            emit wardrobeChanged();
            return true;
        }
    }

    WardrobeTryOnRow row;
    row.jobId = newPbRecordId();
    row.itemId = item.id;
    row.itemName = item.name;
    row.status = QStringLiteral("queued");
    row.statusLine = QStringLiteral("Queued. Runs when dad2023 is awake.");
    row.consentGranted = true;
    m_tryOnRows.append(row);

    saveToDisk();
    emit wardrobeChanged();
    return true;
}

void WardrobeService::setCoupleScopeEnabled(bool enabled)
{
    if (m_coupleScopeEnabled == enabled)
        return;
    m_coupleScopeEnabled = enabled;
    saveToDisk();
    emit wardrobeChanged();
}

QString WardrobeService::addPrivateCoupleItem(const QString &name,
                                              const QString &category,
                                              const QString &necklineOrPrivateNotes,
                                              const QString &photoPath)
{
    if (!m_coupleScopeEnabled)
        return {};
    WardrobeItem item;
    item.name = name;
    item.category = category.trimmed().isEmpty() ? QStringLiteral("evening") : category;
    item.formality = QStringLiteral("smart");
    item.warmth = QStringLiteral("mild");
    item.photoPath = photoPath;
    item.privateCoupleOnly = true;
    item.privateNotes = necklineOrPrivateNotes;
    return upsertItem(item);
}

bool WardrobeService::setPrivateCoupleNotes(const QString &itemId, const QString &notes)
{
    if (!m_coupleScopeEnabled)
        return false;
    const int idx = indexOfItem(itemId.trimmed());
    if (idx < 0)
        return false;
    m_items[idx].privateCoupleOnly = true;
    m_items[idx].privateNotes = notes.trimmed();
    saveToDisk();
    emit wardrobeChanged();
    return true;
}

QVector<WardrobeItem> WardrobeService::publicSafeItems() const
{
    QVector<WardrobeItem> out;
    for (const WardrobeItem &item : m_items) {
        if (!item.privateCoupleOnly)
            out.append(item);
    }
    return out;
}

QVector<WardrobeItem> WardrobeService::visibleItems() const
{
    if (!m_coupleScopeEnabled)
        return publicSafeItems();
    return m_items;
}

QVector<WardrobeItem> WardrobeService::privateCoupleItems() const
{
    if (!m_coupleScopeEnabled)
        return {};
    QVector<WardrobeItem> out;
    for (const WardrobeItem &item : m_items) {
        if (item.privateCoupleOnly)
            out.append(item);
    }
    return out;
}

WardrobeItem WardrobeService::itemById(const QString &id) const
{
    const int idx = indexOfItem(id.trimmed());
    return idx >= 0 ? m_items.at(idx) : WardrobeItem{};
}

int WardrobeService::indexOfItem(const QString &id) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == id)
            return i;
    }
    return -1;
}

void WardrobeService::loadFromDisk()
{
    m_items.clear();
    m_outfits.clear();
    m_tryOnRows.clear();
    m_itemScoreDeltas.clear();
    m_rejectCounts.clear();
    m_warmthBias = 0.0;
    m_formalityBias = 0.0;
    m_coupleScopeEnabled = false;

    if (m_storagePath.isEmpty())
        return;
    QJsonObject root;
    if (!JsonFileStore::read(m_storagePath, &root))
        return;

    m_coupleScopeEnabled = root.value(QStringLiteral("coupleScopeEnabled")).toBool(false);
    m_warmthBias = root.value(QStringLiteral("warmthBias")).toDouble(0.0);
    m_formalityBias = root.value(QStringLiteral("formalityBias")).toDouble(0.0);

    const QJsonObject deltas = root.value(QStringLiteral("itemScoreDeltas")).toObject();
    for (auto it = deltas.begin(); it != deltas.end(); ++it)
        m_itemScoreDeltas.insert(it.key(), it.value().toDouble(0.0));

    const QJsonObject rejects = root.value(QStringLiteral("rejectCounts")).toObject();
    for (auto it = rejects.begin(); it != rejects.end(); ++it)
        m_rejectCounts.insert(it.key(), it.value().toInt(0));

    for (const QJsonValue &val : root.value(QStringLiteral("items")).toArray()) {
        const WardrobeItem item = WardrobeItem::fromJson(val.toObject());
        if (!item.id.isEmpty() && !item.name.isEmpty())
            m_items.append(item);
    }
    for (const QJsonValue &val : root.value(QStringLiteral("outfits")).toArray()) {
        const WardrobeOutfit outfit = WardrobeOutfit::fromJson(val.toObject());
        if (!outfit.dayIso.isEmpty() && !outfit.occasionLabel.isEmpty())
            m_outfits.append(outfit);
    }
    for (const QJsonValue &val : root.value(QStringLiteral("tryOnRows")).toArray()) {
        const WardrobeTryOnRow row = WardrobeTryOnRow::fromJson(val.toObject());
        if (!row.jobId.isEmpty() && !row.itemId.isEmpty() && row.consentGranted)
            m_tryOnRows.append(row);
    }
}

void WardrobeService::saveToDisk() const
{
    if (m_storagePath.isEmpty())
        return;

    QJsonArray itemArr;
    for (const WardrobeItem &item : m_items)
        itemArr.append(item.toJson());

    QJsonArray outfitArr;
    for (const WardrobeOutfit &outfit : m_outfits)
        outfitArr.append(outfit.toJson());

    QJsonArray tryOnArr;
    for (const WardrobeTryOnRow &row : m_tryOnRows)
        tryOnArr.append(row.toJson());

    QJsonObject deltas;
    for (auto it = m_itemScoreDeltas.begin(); it != m_itemScoreDeltas.end(); ++it)
        deltas.insert(it.key(), it.value());

    QJsonObject rejects;
    for (auto it = m_rejectCounts.begin(); it != m_rejectCounts.end(); ++it)
        rejects.insert(it.key(), it.value());

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("coupleScopeEnabled"), m_coupleScopeEnabled);
    root.insert(QStringLiteral("warmthBias"), m_warmthBias);
    root.insert(QStringLiteral("formalityBias"), m_formalityBias);
    root.insert(QStringLiteral("itemScoreDeltas"), deltas);
    root.insert(QStringLiteral("rejectCounts"), rejects);
    root.insert(QStringLiteral("items"), itemArr);
    root.insert(QStringLiteral("outfits"), outfitArr);
    root.insert(QStringLiteral("tryOnRows"), tryOnArr);
    JsonFileStore::write(m_storagePath, root);
}
