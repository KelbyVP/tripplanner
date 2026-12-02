#include "UpdateViewModel.h"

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

UpdateViewModel *UpdateViewModel::create(QQmlEngine *, QJSEngine *)
{
    static UpdateViewModel *s_instance = nullptr;
    if (!s_instance) {
        s_instance = new UpdateViewModel();
    }
    return s_instance;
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

    m_isDownloading = true;
    m_progress = 0.0;
    m_statusMessage.clear();
    emit downloadingChanged();
    emit progressChanged();
    emit statusChanged();

    QString targetPath = UpdateApplier::targetDownloadPath(m_info.version);
    m_service->downloadUpdate(m_info.androidArtifact, targetPath);
}

void UpdateViewModel::dismiss()
{
    m_hasUpdate = false;
    emit updateStateChanged();
}

void UpdateViewModel::openDownloadUrl()
{
    if (!m_service)
        return;
    QUrl url(m_service->updateBaseUrl());
    url.setPath(url.path() + QStringLiteral("/TripPlanner-release.apk"));
    QDesktopServices::openUrl(url);
}
