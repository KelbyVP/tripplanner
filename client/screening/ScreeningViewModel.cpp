#include "screening/ScreeningViewModel.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "screening/MetadataScreenRule.h"
#include "screening/VideoSampler.h"

#include <QDir>
#include <QPair>
#include <QSettings>
#include <QUrl>

namespace {

ScreeningService *g_productionService = nullptr;
const IScreenMediaSource *g_productionMedia = nullptr;
ScreeningViewModel *g_screeningSingleton = nullptr;
ScreeningViewModel::SharePersistHook g_sharePersistHook;

const QLatin1String kVideoKind("video");
const QString kNoticeSettingKey = QStringLiteral("screening/noticeDismissed");

} // namespace

ProposedListModel::ProposedListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void ProposedListModel::setRows(const QVector<ProposedRowView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int ProposedListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant ProposedListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const ProposedRowView &row = m_rows.at(index.row());
    switch (role) {
    case IdRole:
        return row.id;
    case KindLabelRole:
        return row.kindLabel;
    case CaptionRole:
        return row.caption;
    case PosterRole:
        return row.poster;
    case DayDateRole:
        return row.dayDate;
    case ReasonLineRole:
        return row.reasonLine;
    case OverriddenRole:
        return row.overridden;
    case FlaggedMsRole:
        return row.flaggedMs;
    case FlaggedTimeLabelRole:
        return row.flaggedTimeLabel;
    case FlaggedPosterRole:
        return row.flaggedPoster;
    case SharedRole:
        return row.shared;
    default:
        return {};
    }
}

QHash<int, QByteArray> ProposedListModel::roleNames() const
{
    return {{IdRole, "id"},
            {KindLabelRole, "kindLabel"},
            {CaptionRole, "caption"},
            {PosterRole, "poster"},
            {DayDateRole, "dayDate"},
            {ReasonLineRole, "reasonLine"},
            {OverriddenRole, "overridden"},
            {FlaggedMsRole, "flaggedMs"},
            {FlaggedTimeLabelRole, "flaggedTimeLabel"},
            {FlaggedPosterRole, "flaggedPoster"},
            {SharedRole, "shared"}};
}

ScreeningViewModel::ScreeningViewModel(QObject *parent)
    : QObject(parent)
    , m_proposed(this)
    , m_heldBack(this)
{
}

ScreeningViewModel *ScreeningViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    // One instance for every engine, on C++ ownership, matching Ports, Pack and
    // Memories. A fresh model per engine would hand a second gallery its own
    // override set, and an override the traveler took in one would not be known
    // to the other.
    return qmlSingleton<ScreeningViewModel>(engine, [] {
        auto *instance = new ScreeningViewModel(nullptr);
        g_screeningSingleton = instance;
        instance->setService(g_productionService);
        instance->setMedia(g_productionMedia);
        SessionInstall::fire(instance);
        return instance;
    });
}


void ScreeningViewModel::setProductionParts(ScreeningService *service,
                                            const IScreenMediaSource *media)
{
    g_productionService = service;
    g_productionMedia = media;
    if (g_screeningSingleton) {
        g_screeningSingleton->setMedia(media);
        g_screeningSingleton->setService(service);
    }
}

void ScreeningViewModel::setSharePersistHook(SharePersistHook hook)
{
    g_sharePersistHook = std::move(hook);
}

void ScreeningViewModel::setIndex(ICaptureCatalog *index)
{
    if (m_index == index)
        return;
    m_index = index;
    // A new index is a new set. Nothing carries over, including the overrides:
    // they were decisions about items this gallery no longer holds.
    clear();
}

void ScreeningViewModel::setService(ScreeningService *service)
{
    if (m_service == service)
        return;
    m_service = service;
    emit groupsChanged();
}

void ScreeningViewModel::setMedia(const IScreenMediaSource *media)
{
    m_media = media;
}

QAbstractItemModel *ScreeningViewModel::proposed() const
{
    return const_cast<ProposedListModel *>(&m_proposed);
}

QAbstractItemModel *ScreeningViewModel::heldBack() const
{
    return const_cast<ProposedListModel *>(&m_heldBack);
}

int ScreeningViewModel::proposedCount() const
{
    return m_proposed.rowCount();
}

int ScreeningViewModel::heldBackCount() const
{
    return m_heldBack.rowCount();
}

bool ScreeningViewModel::hasItems() const
{
    return proposedCount() + heldBackCount() > 0;
}

bool ScreeningViewModel::ready() const
{
    // K7. The service mirrors the backend and only the backend. There is no
    // second condition here that could make the screen claim more than the
    // classifier can support.
    return m_service && m_service->ready();
}

QString ScreeningViewModel::pageTitle() const
{
    return QStringLiteral("Proposed share");
}

QString ScreeningViewModel::proposedTitle() const
{
    // product-spec 10.7 names the two groups. Its words, not new ones.
    return QStringLiteral("Proposed");
}

QString ScreeningViewModel::heldBackTitle() const
{
    return QStringLiteral("Held back");
}

QString ScreeningViewModel::proposedEmptyLine() const
{
    return QStringLiteral("Nothing is proposed.");
}

QString ScreeningViewModel::heldBackEmptyLine() const
{
    return QStringLiteral("Nothing is held back.");
}

QString ScreeningViewModel::overrideLabel() const
{
    // 10.7: "The user can override a held-back item and share it anyway."
    return QStringLiteral("Share anyway");
}

QString ScreeningViewModel::undoLabel() const
{
    return QStringLiteral("Undo");
}

QString ScreeningViewModel::overriddenLabel() const
{
    return QStringLiteral("Overridden");
}

QString ScreeningViewModel::backLabel() const
{
    // Leave-by's word, not a second one for the same idea.
    return QStringLiteral("Back");
}

QString ScreeningViewModel::notReadyLine() const
{
    if (ready())
        return {};
    // Said once, at the top of the page, for the whole set. K3 and K7: with no
    // model there is nothing the app can propose, and this is the sentence that
    // admits it rather than dressing an unclassified item as a judged one.
    return QStringLiteral("No screening model yet, so nothing is proposed.");
}

QString ScreeningViewModel::reasonLineFor(ScreenCategory category) const
{
    // Human copy. The tokens in ScreenVerdict.h are for index.json and are
    // deliberately not UI text; these are the sentences 10.7 asks the app to
    // state, once, per held-back item.
    switch (category) {
    case ScreenCategory::Nudity:
        return QStringLiteral("This looks like nudity.");
    case ScreenCategory::IntimateContext:
        return QStringLiteral("This looks like a private moment.");
    case ScreenCategory::Document:
        return QStringLiteral("This looks like a document or a card.");
    case ScreenCategory::Medical:
        return QStringLiteral("This looks medical.");
    case ScreenCategory::OtherChildren:
        return QStringLiteral("There is another family's child here.");
    case ScreenCategory::Screenshot:
        return QStringLiteral("This looks like a screenshot.");
    case ScreenCategory::Unflattering:
        break;
    }
    return QStringLiteral("Someone's eyes are closed.");
}

QString ScreeningViewModel::unreadableLine() const
{
    return QStringLiteral("This could not be screened.");
}

QString ScreeningViewModel::proposedTabLabel() const
{
    return QStringLiteral("%1 (%2)").arg(proposedTitle()).arg(proposedCount());
}

QString ScreeningViewModel::heldBackTabLabel() const
{
    return QStringLiteral("%1 (%2)").arg(heldBackTitle()).arg(heldBackCount());
}

void ScreeningViewModel::setTargetScope(const QString &scope)
{
    const QString clean = scope.trimmed().isEmpty() ? QStringLiteral("Trip") : scope.trimmed();
    if (m_targetScope == clean)
        return;
    m_targetScope = clean;
    emit targetScopeChanged();
}

QString ScreeningViewModel::audienceLine() const
{
    return QStringLiteral("Sharing with %1").arg(m_targetScope);
}

bool ScreeningViewModel::showFirstNotice() const
{
    QSettings settings;
    return !settings.value(kNoticeSettingKey, false).toBool();
}

QString ScreeningViewModel::firstNoticeLine() const
{
    return QStringLiteral("Nothing moves until you approve");
}

QString ScreeningViewModel::dismissNoticeLabel() const
{
    return QStringLiteral("Got it");
}

QString ScreeningViewModel::approveLabel() const
{
    return QStringLiteral("Approve %1").arg(proposedCount());
}

QString ScreeningViewModel::revokeLabel() const
{
    return QStringLiteral("Unshare");
}

void ScreeningViewModel::dismissNotice()
{
    QSettings settings;
    if (!settings.value(kNoticeSettingKey, false).toBool()) {
        settings.setValue(kNoticeSettingKey, true);
        emit noticeChanged();
    }
}

QString ScreeningViewModel::formatFlaggedMs(int ms)
{
    if (ms < 0)
        return {};
    const int totalSec = ms / 1000;
    const int mins = totalSec / 60;
    const int secs = totalSec % 60;
    return QStringLiteral("Flagged at %1:%2")
        .arg(mins)
        .arg(secs, 2, 10, QLatin1Char('0'));
}

void ScreeningViewModel::jumpToFlaggedFrame(const QString &id)
{
    for (const ScreenedItem &item : m_items) {
        if (item.row.id != id || item.flaggedMs < 0)
            continue;
        m_previewItemId = id;
        m_previewPoster = item.flaggedPoster.isEmpty() ? posterUrlOf(item.row) : item.flaggedPoster;
        m_previewTimeLine = formatFlaggedMs(item.flaggedMs);
        emit previewChanged();
        emit videoJumpRequested(id, item.flaggedMs);
        return;
    }
}

void ScreeningViewModel::closeFlaggedPreview()
{
    if (m_previewItemId.isEmpty() && m_previewPoster.isEmpty())
        return;
    m_previewItemId.clear();
    m_previewPoster.clear();
    m_previewTimeLine.clear();
    emit previewChanged();
}

int ScreeningViewModel::approveProposed()
{
    QStringList ids;
    for (const ScreenedItem &item : m_items) {
        const bool passed = item.verdict.outcome == ScreenOutcome::Proposed;
        const bool overridden = m_overridden.contains(item.row.id);
        if (!passed && !overridden)
            continue;
        ids.append(item.row.id);
        m_approvedIds.insert(item.row.id);
        if (g_sharePersistHook && m_index)
            g_sharePersistHook(m_index, item.row.id, m_targetScope, true);
    }
    dismissNotice();
    if (ids.isEmpty())
        return 0;
    m_lastApprovedIds = ids;
    rebuild();
    emit shareApproved(QVariant(ids), m_targetScope);
    return ids.size();
}

bool ScreeningViewModel::revokeShared(const QString &memoryId)
{
    if (memoryId.trimmed().isEmpty())
        return false;
    const bool hadLocal = m_approvedIds.remove(memoryId);
    bool persisted = false;
    if (g_sharePersistHook && m_index)
        persisted = g_sharePersistHook(m_index, memoryId, m_targetScope, false);
    if (!hadLocal && !persisted)
        return false;
    m_lastApprovedIds.removeAll(memoryId);
    rebuild();
    emit sharedRevoked(memoryId);
    return true;
}

void ScreeningViewModel::screenAll()
{
    screenSet(QString(), true);
}

void ScreeningViewModel::screenDay(const QString &dayDate)
{
    screenSet(dayDate, false);
}

void ScreeningViewModel::clear()
{
    m_items.clear();
    m_overridden.clear();
    m_approvedIds.clear();
    m_lastApprovedIds.clear();
    closeFlaggedPreview();
    rebuild();
}

void ScreeningViewModel::overrideHeldBack(const QString &id)
{
    // Idempotent, and silent when it changes nothing. A second tap on an item
    // the traveler has already decided about must not restate anything.
    if (id.isEmpty() || m_overridden.contains(id))
        return;
    for (const ScreenedItem &item : m_items) {
        if (item.row.id != id)
            continue;
        // Nothing to override: the app never recommended against this one.
        if (item.verdict.outcome == ScreenOutcome::Proposed)
            return;
        m_overridden.insert(id);
        rebuild();
        return;
    }
}

void ScreeningViewModel::undoOverride(const QString &id)
{
    if (!m_overridden.remove(id))
        return;
    rebuild();
}

void ScreeningViewModel::screenSet(const QString &dayDate, bool everyDay)
{
    // K11. This is the promotion-time run, on the set being promoted.
    //
    // PR 6 gave the verdict a model to be keyed against, so it is now both read
    // and written. The whole of the caching rule is the three lines below, and
    // it fails closed in every direction it can: a backend that names no model
    // has an incomplete key, an incomplete key equals nothing, so nothing on
    // disk is reused and nothing is written. That is exactly PR 5's behaviour,
    // which is what a build with no model still gets.
    m_items.clear();
    closeFlaggedPreview();
    if (m_index && m_service && m_media) {
        const ScreenModelKey live = m_service->modelKey();
        const bool keyed = live.isComplete();
        QVector<QPair<QString, ScreenVerdict>> fresh;
        for (const CaptureRecord &row : m_index->listVisible()) {
            if (!everyDay && row.dayDate != dayDate)
                continue;
            if (row.scopeKind == QLatin1String("trip"))
                m_approvedIds.insert(row.id);
            if (keyed && row.screen.has_value() && row.screen->model == live) {
                ScreenedItem cached;
                cached.row = row;
                cached.verdict = *row.screen;
                if (row.kind == kVideoKind && cached.verdict.outcome != ScreenOutcome::Proposed) {
                    const QString path = absolutePathOf(row.path);
                    const QVector<int> times =
                        VideoSampler::sampleTimesMs(row.durationMs, m_media->sceneChangesMs(path));
                    if (!times.isEmpty())
                        cached.flaggedMs = times.first();
                }
                m_items.append(cached);
                continue;
            }
            ScreenedItem evaluated = evaluateRow(row);
            evaluated.verdict.model = live;
            if (keyed)
                fresh.append({row.id, evaluated.verdict});
            m_items.append(evaluated);
        }
        // One write for the pass, not one per item: the ledger is a single file
        // and rewriting it per item is quadratic in the size of the library.
        if (!fresh.isEmpty())
            m_index->setScreenVerdicts(fresh);
    }
    rebuild();
}

ScreeningViewModel::ScreenedItem ScreeningViewModel::evaluateRow(const CaptureRecord &row) const
{
    ScreenedItem out;
    out.row = row;
    const QString path = absolutePathOf(row.path);
    const QByteArray bytes = path.isEmpty() ? QByteArray() : m_media->bytes(path);
    const ScreenMetadata meta = screenMetadataFrom(row.mime, row.source, bytes);
    if (row.kind == kVideoKind) {
        const QVector<int> times =
            VideoSampler::sampleTimesMs(row.durationMs, m_media->sceneChangesMs(path));
        const QVector<QByteArray> frames = m_media->frames(path, times);
        out.verdict = m_service->screenClip(frames, meta);
        if (out.verdict.outcome != ScreenOutcome::Proposed && !frames.isEmpty()) {
            for (int i = 0; i < frames.size() && i < times.size(); ++i) {
                const ScreenVerdict one = m_service->screen(frames.at(i), meta);
                if (one.outcome != ScreenOutcome::Proposed) {
                    out.flaggedMs = times.at(i);
                    out.flaggedPoster = QStringLiteral("data:image/jpeg;base64,")
                        + QString::fromLatin1(frames.at(i).toBase64());
                    break;
                }
            }
        }
        return out;
    }
    if (bytes.isEmpty()) {
        out.verdict = m_service->screenClip({}, meta);
        return out;
    }
    out.verdict = m_service->screen(bytes, meta);
    return out;
}

ScreenVerdict ScreeningViewModel::screenRow(const CaptureRecord &row) const
{
    return evaluateRow(row).verdict;
}

void ScreeningViewModel::rebuild()
{
    QVector<ProposedRowView> proposedRows;
    QVector<ProposedRowView> heldRows;
    for (const ScreenedItem &item : m_items) {
        const bool passed = item.verdict.outcome == ScreenOutcome::Proposed;
        const bool overridden = m_overridden.contains(item.row.id);
        ProposedRowView view;
        view.id = item.row.id;
        view.kindLabel = kindLabelOf(item.row.kind);
        view.caption = item.row.caption.isEmpty() ? view.kindLabel : item.row.caption;
        view.poster = posterUrlOf(item.row);
        view.dayDate = item.row.dayDate;
        view.shared = m_approvedIds.contains(item.row.id)
            || item.row.scopeKind == QLatin1String("trip");
        if (passed || overridden) {
            view.overridden = overridden && !passed;
            // No reason line here, ever. 10.7: the app states its reason and
            // does not argue twice, and it already stated it in Held back.
            proposedRows.append(view);
        } else {
            view.reasonLine = reasonLineOf(item.verdict);
            view.flaggedMs = item.flaggedMs;
            view.flaggedTimeLabel = formatFlaggedMs(item.flaggedMs);
            view.flaggedPoster = item.flaggedPoster;
            heldRows.append(view);
        }
    }
    m_proposed.setRows(proposedRows);
    m_heldBack.setRows(heldRows);
    emit groupsChanged();
}

QString ScreeningViewModel::absolutePathOf(const QString &relative) const
{
    const QString root = m_index ? m_index->mediaRoot() : QString();
    if (root.isEmpty() || relative.isEmpty())
        return {};
    return QDir(root).filePath(relative);
}

QString ScreeningViewModel::posterUrlOf(const CaptureRecord &row) const
{
    const QString relative = row.poster.isEmpty() ? row.path : row.poster;
    const QString path = absolutePathOf(relative);
    if (path.isEmpty())
        return {};
    return QUrl::fromLocalFile(path).toString();
}

QString ScreeningViewModel::kindLabelOf(const QString &kind) const
{
    if (kind == QLatin1String("photo"))
        return QStringLiteral("Photo");
    if (kind == kVideoKind)
        return QStringLiteral("Video");
    if (kind == QLatin1String("voice"))
        return QStringLiteral("Voice note");
    return QStringLiteral("Note");
}

QString ScreeningViewModel::reasonLineOf(const ScreenVerdict &verdict) const
{
    // Something fired: name it. This holds whether or not the app is ready,
    // because readiness gates Proposed and never detection (PR 1, K6, K7).
    if (verdict.reason.has_value())
        return reasonLineFor(*verdict.reason);
    // Nothing fired and the app cannot classify. The page banner has already
    // said why, once, so the row says nothing.
    if (!ready())
        return {};
    // The app can classify, and could not read this one.
    return unreadableLine();
}
