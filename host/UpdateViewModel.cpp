#include "UpdateViewModel.h"
#include "QmlSingleton.h"

#include "UpdateApplier.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QUrl>

UpdateViewModel::UpdateViewModel(QObject *parent)
    : QObject(parent)
    , m_service(UpdateService::instance())
{
    if (m_service) {
        connect(m_service, &UpdateService::updateChecked, this, [this](bool available, const UpdateInfo &info) {
            m_hasUpdate = available;
            m_info = info;
            emit updateStateChanged();
        });

        connect(m_service, &UpdateService::checkFailed, this, [this](const QString &err) {
            m_statusMessage = err;
            emit statusChanged();
        });

        connect(m_service, &UpdateService::downloadProgress, this, [this](qint64 rcv, qint64 total) {
            if (total > 0) {
                m_progress = static_cast<qreal>(rcv) / static_cast<qreal>(total);
                emit progressChanged();
            }
        });

        connect(m_service, &UpdateService::downloadFinished, this, [this](const QString &filePath) {
            m_isDownloading = false;
            emit downloadingChanged();
            QString err;
            if (!UpdateApplier::applyPackage(filePath, &err)) {
                m_statusMessage = err;
                emit statusChanged();
            } else {
                dismiss();
            }
        });

        connect(m_service, &UpdateService::downloadFailed, this, [this](const QString &err) {
            m_isDownloading = false;
            m_statusMessage = err;
            emit downloadingChanged();
            emit statusChanged();
        });
    }
}

UpdateViewModel *UpdateViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<UpdateViewModel>(engine, [] { return new UpdateViewModel(nullptr); });
}

UpdateArtifact UpdateViewModel::activeArtifact() const
{
    const UpdatePlatform platform = UpdateService::currentPlatform();
    if (platform != UpdatePlatform::Unsupported)
        return m_info.artifactForPlatform(platform);
    if (m_info.windowsArtifact.isValid())
        return m_info.windowsArtifact;
    return m_info.androidArtifact;
}

bool UpdateViewModel::canDownload() const
{
    return m_hasUpdate && activeArtifact().isValid();
}

QString UpdateViewModel::currentVersion() const
{
    if (m_service)
        return m_service->currentVersion();
    return QCoreApplication::applicationVersion();
}

void UpdateViewModel::checkForUpdate()
{
    if (m_service)
        m_service->checkForUpdate();
}

void UpdateViewModel::downloadAndInstall()
{
    if (!m_service || !m_hasUpdate)
        return;

    const UpdateArtifact artifact = activeArtifact();
    if (!artifact.isValid()) {
        m_statusMessage = QStringLiteral("No update package is available for this platform.");
        emit statusChanged();
        return;
    }

    m_isDownloading = true;
    m_progress = 0.0;
    m_statusMessage.clear();
    emit downloadingChanged();
    emit progressChanged();
    emit statusChanged();

    const QString targetPath = UpdateApplier::targetDownloadPath(m_info.version, artifact.url);
    m_service->downloadUpdate(artifact, targetPath);
}

void UpdateViewModel::dismiss()
{
    m_hasUpdate = false;
    emit updateStateChanged();
}

QUrl UpdateViewModel::resolvedDownloadUrl() const
{
    const UpdateArtifact artifact = activeArtifact();
    if (artifact.isValid())
        return artifact.url;
    if (!m_service)
        return {};
    QUrl url(m_service->updateBaseUrl());
    QString path = url.path();
    if (path.endsWith(QLatin1Char('/')))
        path.chop(1);
    const QString fallbackFile = (UpdateService::currentPlatform() == UpdatePlatform::WindowsX64)
        ? QStringLiteral("/TripPlanner-Setup.exe")
        : QStringLiteral("/TripPlanner-release.apk");
    url.setPath(path + fallbackFile);
    return url;
}

void UpdateViewModel::openDownloadUrl()
{
    const QUrl url = resolvedDownloadUrl();
    if (url.isValid() && !url.isEmpty())
        QDesktopServices::openUrl(url);
}
