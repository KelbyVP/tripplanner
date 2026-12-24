#include "SettingsModel.h"
#include "AppPaths.h"
#include "JsonFileStore.h"
#include "QmlSingleton.h"
#include "SkinCatalogue.h"
#include "capture/CaptureController.h"
#include "capture/CaptureIndex.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QQmlEngine>
#include <QRandomGenerator>
#include <QSysInfo>
#include <QVariantMap>

namespace {

SettingsModel::LeaveByDemoHook &demoHook()
{
    static SettingsModel::LeaveByDemoHook hook = nullptr;
    return hook;
}

SettingsModel::InviteMintHook &inviteHook()
{
    static SettingsModel::InviteMintHook hook = nullptr;
    return hook;
}

QString formatMegabytes(qint64 bytes)
{
    if (bytes <= 0)
        return QStringLiteral("0 MB");
    const double mb = double(bytes) / (1024.0 * 1024.0);
    if (mb >= 1024.0)
        return QStringLiteral("%1 GB").arg(mb / 1024.0, 0, 'f', 1);
    return QStringLiteral("%1 MB").arg(mb, 0, 'f', 1);
}

QVariantMap makeDefaultCurrentDevice()
{
    QVariantMap row;
    row.insert(QStringLiteral("id"), QStringLiteral("local-this-device"));
    const QString host = QSysInfo::machineHostName().trimmed();
    row.insert(QStringLiteral("name"), host.isEmpty() ? QStringLiteral("Local device") : host);
    row.insert(QStringLiteral("platform"), QSysInfo::prettyProductName());
    row.insert(QStringLiteral("current"), true);
    row.insert(QStringLiteral("revoked"), false);
    return row;
}

SkinCategoryMap::Light parseLight(const QString &s)
{
    const QString k = s.trimmed().toLower();
    if (k == QLatin1String("bright"))
        return SkinCategoryMap::Light::Bright;
    if (k == QLatin1String("indoor"))
        return SkinCategoryMap::Light::Indoor;
    if (k == QLatin1String("dark"))
        return SkinCategoryMap::Light::Dark;
    return SkinCategoryMap::Light::Sun;
}

SkinCategoryMap::Time parseTime(const QString &s)
{
    const QString k = s.trimmed().toLower();
    if (k == QLatin1String("dusk"))
        return SkinCategoryMap::Time::Dusk;
    if (k == QLatin1String("night"))
        return SkinCategoryMap::Time::Night;
    return SkinCategoryMap::Time::Day;
}

SkinCategoryMap::Place parsePlace(const QString &s)
{
    const QString k = s.trimmed().toLower();
    if (k == QLatin1String("intransit") || k == QLatin1String("in_transit"))
        return SkinCategoryMap::Place::InTransit;
    if (k == QLatin1String("atplace") || k == QLatin1String("at_place"))
        return SkinCategoryMap::Place::AtPlace;
    return SkinCategoryMap::Place::Unknown;
}

} // namespace

SettingsModel::SettingsModel(QObject *parent)
    : QObject(parent)
    , m_map(QString())
{
    m_devices.append(makeDefaultCurrentDevice());
}

SettingsModel *SettingsModel::instance()
{
    static SettingsModel *const settings = [] {
        auto *const s = new SettingsModel(nullptr);
        s->setStoreRoot(AppPaths::appData());
        return s;
    }();
    return settings;
}

SettingsModel *SettingsModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<SettingsModel>(engine, [] { return SettingsModel::instance(); });
}

void SettingsModel::setStoreRoot(const QString &storeRoot)
{
    m_storeRoot = storeRoot.trimmed();
    m_map.setStoreRoot(m_storeRoot);
    loadSettingsState();
    refreshStorage();
}

void SettingsModel::loadSettingsState()
{
    if (m_storeRoot.isEmpty())
        return;

    const QString path = QDir(m_storeRoot).filePath(QStringLiteral("settings/preferences.json"));
    QJsonObject body;
    if (JsonFileStore::read(path, &body)) {
        if (body.contains(QStringLiteral("autoSkinProposals")))
            m_autoProposals = body.value(QStringLiteral("autoSkinProposals")).toBool(true);
        m_mintedInviteCode = body.value(QStringLiteral("lastInviteCode")).toString();
        m_mintedInviteMeta = body.value(QStringLiteral("lastInviteMeta")).toString();
        if (body.value(QStringLiteral("devices")).isArray()) {
            QVariantList loaded;
            for (const QJsonValue &val : body.value(QStringLiteral("devices")).toArray()) {
                const QJsonObject d = val.toObject();
                const QString id = d.value(QStringLiteral("id")).toString().trimmed();
                if (id.isEmpty())
                    continue;
                QVariantMap row;
                row.insert(QStringLiteral("id"), id);
                row.insert(QStringLiteral("name"), d.value(QStringLiteral("name")).toString());
                row.insert(QStringLiteral("platform"), d.value(QStringLiteral("platform")).toString());
                row.insert(QStringLiteral("current"), d.value(QStringLiteral("current")).toBool(false));
                row.insert(QStringLiteral("revoked"), d.value(QStringLiteral("revoked")).toBool(false));
                loaded.append(row);
            }
            if (!loaded.isEmpty())
                m_devices = loaded;
        }
    }
}

void SettingsModel::saveSettingsState() const
{
    if (m_storeRoot.isEmpty())
        return;

    QJsonObject body;
    body.insert(QStringLiteral("version"), 1);
    body.insert(QStringLiteral("autoSkinProposals"), m_autoProposals);
    body.insert(QStringLiteral("lastInviteCode"), m_mintedInviteCode);
    body.insert(QStringLiteral("lastInviteMeta"), m_mintedInviteMeta);
    QJsonArray devArr;
    for (const QVariant &item : m_devices) {
        const QVariantMap d = item.toMap();
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), d.value(QStringLiteral("id")).toString());
        obj.insert(QStringLiteral("name"), d.value(QStringLiteral("name")).toString());
        obj.insert(QStringLiteral("platform"), d.value(QStringLiteral("platform")).toString());
        obj.insert(QStringLiteral("current"), d.value(QStringLiteral("current")).toBool());
        obj.insert(QStringLiteral("revoked"), d.value(QStringLiteral("revoked")).toBool());
        devArr.append(obj);
    }
    body.insert(QStringLiteral("devices"), devArr);

    const QString path = QDir(m_storeRoot).filePath(QStringLiteral("settings/preferences.json"));
    JsonFileStore::write(path, body);
}

QString SettingsModel::labelFor(const QString &categoryId) const
{
    QString label;
    for (const SkinCategoryMap::Row &row : SkinCategoryMap::rows()) {
        if (row.id == categoryId) {
            label = row.label;
            break;
        }
    }
    Q_ASSERT(!label.isEmpty());
    return label;
}

QVariantList SettingsModel::categories() const
{
    QVariantList rows;
    for (const SkinCategoryMap::Row &row : SkinCategoryMap::rows()) {
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), row.id);
        entry.insert(QStringLiteral("label"), row.label);
        const QString skinId = m_map.skinFor(row.id);
        entry.insert(QStringLiteral("skinId"), skinId);
        entry.insert(QStringLiteral("skinName"),
                     skinId.isEmpty() ? QString()
                                      : SkinCatalogue::byId(skinId).name);
        rows.push_back(entry);
    }
    return rows;
}

QVariantList SettingsModel::skinChoices() const
{
    QVariantList choices;
    for (const SkinTokens &skin : SkinCatalogue::all()) {
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), skin.id);
        entry.insert(QStringLiteral("name"), skin.name);
        choices.push_back(entry);
    }
    return choices;
}

void SettingsModel::setCategorySkin(const QString &categoryId, const QString &skinId)
{
    if (!m_map.setCategorySkin(categoryId, skinId))
        return;
    emit categoriesChanged();
}

void SettingsModel::resetMap()
{
    m_map.reset();
    emit categoriesChanged();
}

void SettingsModel::setAutoSkinProposals(bool enabled)
{
    if (m_autoProposals == enabled)
        return;
    m_autoProposals = enabled;
    saveSettingsState();
    emit autoSkinProposalsChanged();
}

QString SettingsModel::evaluateAutoSkin(const QString &light,
                                        const QString &time,
                                        const QString &place,
                                        bool leaveByOpen) const
{
    const SkinCategoryMap::AutoProposal prop = m_map.evaluateAutoProposal(
        parseLight(light), parseTime(time), parsePlace(place), leaveByOpen, m_autoProposals);
    return prop.skinId;
}

void SettingsModel::setStorageBytesOverride(qint64 photoBytes, qint64 videoBytes, qint64 audioBytes)
{
    m_hasStorageOverride = true;
    m_photoBytes = qMax<qint64>(0, photoBytes);
    m_videoBytes = qMax<qint64>(0, videoBytes);
    m_audioBytes = qMax<qint64>(0, audioBytes);
    emit storageChanged();
}

void SettingsModel::refreshStorage()
{
    if (m_hasStorageOverride)
        return;

    qint64 photos = 0;
    qint64 videos = 0;
    qint64 audios = 0;
    if (CaptureController *cap = CaptureController::instance()) {
        if (CaptureIndex *idx = cap->index()) {
            const QString dir = idx->mediaRoot();
            for (const CaptureRecord &rec : idx->listVisible()) {
                qint64 bytes = rec.bytes;
                if (bytes <= 0 && !dir.isEmpty() && !rec.path.isEmpty())
                    bytes = QFileInfo(QDir(dir).filePath(rec.path)).size();
                if (rec.kind == QLatin1String("photo"))
                    photos += qMax<qint64>(0, bytes);
                else if (rec.kind == QLatin1String("video"))
                    videos += qMax<qint64>(0, bytes);
                else if (rec.kind == QLatin1String("voice"))
                    audios += qMax<qint64>(0, bytes);
            }
        }
    }
    if (m_photoBytes != photos || m_videoBytes != videos || m_audioBytes != audios) {
        m_photoBytes = photos;
        m_videoBytes = videos;
        m_audioBytes = audios;
        emit storageChanged();
    }
}

QString SettingsModel::storageSummaryLine() const
{
    return QStringLiteral("Photos %1 · Video %2 · Audio %3")
        .arg(formatMegabytes(m_photoBytes),
             formatMegabytes(m_videoBytes),
             formatMegabytes(m_audioBytes));
}

void SettingsModel::registerDevice(const QString &id, const QString &name,
                                   const QString &platform, bool current)
{
    const QString trimmedId = id.trimmed();
    if (trimmedId.isEmpty())
        return;

    for (int i = 0; i < m_devices.size(); ++i) {
        QVariantMap d = m_devices.at(i).toMap();
        if (d.value(QStringLiteral("id")).toString() == trimmedId) {
            d.insert(QStringLiteral("name"), name.trimmed().isEmpty() ? trimmedId : name.trimmed());
            d.insert(QStringLiteral("platform"), platform.trimmed());
            d.insert(QStringLiteral("current"), current);
            m_devices[i] = d;
            saveSettingsState();
            emit devicesChanged();
            return;
        }
    }

    QVariantMap row;
    row.insert(QStringLiteral("id"), trimmedId);
    row.insert(QStringLiteral("name"), name.trimmed().isEmpty() ? trimmedId : name.trimmed());
    row.insert(QStringLiteral("platform"), platform.trimmed());
    row.insert(QStringLiteral("current"), current);
    row.insert(QStringLiteral("revoked"), false);
    m_devices.append(row);
    saveSettingsState();
    emit devicesChanged();
}

bool SettingsModel::revokeDevice(const QString &deviceId)
{
    const QString target = deviceId.trimmed();
    if (target.isEmpty())
        return false;

    for (int i = 0; i < m_devices.size(); ++i) {
        QVariantMap d = m_devices.at(i).toMap();
        if (d.value(QStringLiteral("id")).toString() != target)
            continue;
        if (d.value(QStringLiteral("current")).toBool())
            return false;
        if (d.value(QStringLiteral("revoked")).toBool())
            return true;
        d.insert(QStringLiteral("revoked"), true);
        m_devices[i] = d;
        saveSettingsState();
        emit devicesChanged();
        emit deviceRevoked(target);
        return true;
    }
    return false;
}

QVariantList SettingsModel::inviteScopes() const
{
    QVariantList out;
    auto push = [&out](const QString &id, const QString &label) {
        QVariantMap row;
        row.insert(QStringLiteral("id"), id);
        row.insert(QStringLiteral("label"), label);
        out.append(row);
    };
    push(QStringLiteral("couple"), QStringLiteral("Couple"));
    push(QStringLiteral("trip"), QStringLiteral("Whole trip"));
    push(QStringLiteral("family"), QStringLiteral("Family viewer"));
    return out;
}

void SettingsModel::setSelectedInviteScope(const QString &scope)
{
    const QString trimmed = scope.trimmed();
    if (trimmed.isEmpty() || m_selectedInviteScope == trimmed)
        return;
    m_selectedInviteScope = trimmed;
    emit inviteChanged();
}

QString SettingsModel::mintInvite()
{
    QString code;
    if (const InviteMintHook hook = inviteHook())
        code = hook(m_selectedInviteScope).trimmed();

    if (code.isEmpty()) {
        static const char kAlphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
        QString generated;
        generated.reserve(9);
        for (int i = 0; i < 8; ++i) {
            if (i == 4)
                generated.append(QLatin1Char('-'));
            const quint32 idx = QRandomGenerator::system()->bounded(32);
            generated.append(QLatin1Char(kAlphabet[idx]));
        }
        code = generated;
    }

    QString scopeLabel = m_selectedInviteScope;
    for (const QVariant &item : inviteScopes()) {
        const QVariantMap map = item.toMap();
        if (map.value(QStringLiteral("id")).toString() == m_selectedInviteScope) {
            scopeLabel = map.value(QStringLiteral("label")).toString();
            break;
        }
    }

    m_mintedInviteCode = code;
    m_mintedInviteMeta = scopeLabel + QStringLiteral(" · active for 48 hours");
    saveSettingsState();
    emit inviteChanged();
    emit inviteMinted(m_mintedInviteCode, m_selectedInviteScope);
    return m_mintedInviteCode;
}

void SettingsModel::setInviteMintHook(InviteMintHook hook)
{
    inviteHook() = hook;
}

void SettingsModel::setLeaveByDemoHook(LeaveByDemoHook hook)
{
    demoHook() = hook;
}

void SettingsModel::previewLeaveByDemo(const QString &state)
{
    const LeaveByDemoHook hook = demoHook();
    if (hook)
        hook(state);
}
