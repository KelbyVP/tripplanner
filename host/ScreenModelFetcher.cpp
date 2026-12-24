#include "ScreenModelFetcher.h"

#include "AppPaths.h"
#include "ProductionEndpoints.h"
#include "UpdateDownloader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>

ScreenModelFetcher::ScreenModelFetcher(IHttpGet *http, QObject *parent)
    : QObject(parent)
    , m_http(http ? http : &m_ownedHttp)
    , m_appDataDir(AppPaths::appData())
    , m_expectedSha256(QString::fromLatin1(kDefaultScreenModelSha256))
{
    const QString envUrl = qEnvironmentVariable("TP_SCREEN_MODEL_URL").trimmed();
    m_modelUrl = QUrl(!envUrl.isEmpty() ? envUrl : QString::fromLatin1(kDefaultScreenModelUrl));
}

void ScreenModelFetcher::setAppDataDir(const QString &dir)
{
    m_appDataDir = dir.trimmed();
}

void ScreenModelFetcher::setModelUrl(const QUrl &url)
{
    m_modelUrl = url;
}

void ScreenModelFetcher::setExpectedSha256(const QString &sha256)
{
    m_expectedSha256 = sha256.trimmed().toLower();
}

QString ScreenModelFetcher::modelPath() const
{
    const QString root = m_appDataDir.isEmpty() ? AppPaths::appData() : m_appDataDir;
    // Keep the filename literal ASCII (fromLatin1, never QStringLiteral) so
    // android-package.ps1's UTF-16LE RCC shrink check only fires when Qt RCC
    // embeds clip_vision_int8.onnx in libTripPlannerApp.
    return QDir(root).filePath(QString::fromLatin1("models/clip_vision_int8.onnx"));
}

void ScreenModelFetcher::cancel()
{
    m_ownedHttp.cancelDownload();
}

void ScreenModelFetcher::ensureModel()
{
    const QString expected = m_expectedSha256.trimmed().toLower();
    if (expected.isEmpty()) {
        emit modelFailed(QStringLiteral("Missing expected SHA-256 pin for screen model"));
        return;
    }

    const QString targetPath = modelPath();
    if (QFileInfo::exists(targetPath)) {
        if (UpdateDownloader::verifyFileSha256(targetPath, expected)) {
            emit modelReady(targetPath);
            return;
        }
        QFile::remove(targetPath);
    }

    if (!m_modelUrl.isValid() || m_modelUrl.isEmpty()) {
        emit modelFailed(QStringLiteral("Invalid screen model URL"));
        return;
    }

    if (m_inFlight)
        return;
    m_inFlight = true;

    UpdateArtifact artifact;
    artifact.url = m_modelUrl;
    artifact.sha256 = expected;

    const QPointer<ScreenModelFetcher> self(this);
    UpdateDownloader::save(
        *m_http, artifact, targetPath,
        [self](qint64 received, qint64 total) {
            if (self)
                emit self->downloadProgress(received, total);
        },
        [self](const QString &path, const QString &error) {
            if (!self)
                return;
            self->m_inFlight = false;
            if (!error.isEmpty())
                emit self->modelFailed(error);
            else
                emit self->modelReady(path);
        });
}
