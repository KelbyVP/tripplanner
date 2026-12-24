#include "speech/SpeechController.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QPointer>
#include <QStandardPaths>

namespace {

bool g_usePlatformDefault = false;
PlatformSpeechBackend::AndroidAvailableFn g_androidAvail;
PlatformSpeechBackend::AndroidStartFn g_androidStart;
PlatformSpeechBackend::AndroidCancelFn g_androidCancel;

#ifdef Q_OS_WIN
QString resolvePowerShellExe()
{
    static const QString exe = [] {
        const QString winPs = QStandardPaths::findExecutable(QStringLiteral("powershell.exe"));
        if (!winPs.isEmpty())
            return winPs;
        return QStandardPaths::findExecutable(QStringLiteral("pwsh.exe"));
    }();
    return exe;
}
#endif

} // namespace

PlatformSpeechBackend::PlatformSpeechBackend(QObject *parent)
    : ISpeechBackend(parent)
{
}

PlatformSpeechBackend::~PlatformSpeechBackend()
{
    cancel();
}

void PlatformSpeechBackend::setAndroidHooks(AndroidAvailableFn availFn,
                                            AndroidStartFn startFn,
                                            AndroidCancelFn cancelFn)
{
    g_androidAvail = std::move(availFn);
    g_androidStart = std::move(startFn);
    g_androidCancel = std::move(cancelFn);
}

bool PlatformSpeechBackend::available() const
{
    if (g_androidAvail)
        return g_androidAvail();
#ifdef Q_OS_WIN
    return !resolvePowerShellExe().isEmpty();
#else
    return false;
#endif
}

void PlatformSpeechBackend::start(const QString &path)
{
    cancel();
    m_active = true;
    const quint64 gen = ++m_generation;
    QPointer<PlatformSpeechBackend> self(this);

    if (g_androidStart) {
        g_androidStart(
            path,
            [self, gen](const QString &text) {
                if (!self || !self->m_active || self->m_generation != gen)
                    return;
                self->m_active = false;
                emit self->recognized(text.trimmed());
            },
            [self, gen](const QString &err) {
                if (!self || !self->m_active || self->m_generation != gen)
                    return;
                self->m_active = false;
                emit self->error(err);
            });
        return;
    }

#ifdef Q_OS_WIN
    const QString psExe = resolvePowerShellExe();
    if (psExe.isEmpty() || path.trimmed().isEmpty() || !QFileInfo::exists(path)) {
        QTimer::singleShot(0, this, [self, gen] {
            if (!self || !self->m_active || self->m_generation != gen)
                return;
            self->m_active = false;
            emit self->error(QStringLiteral("Audio file unavailable for speech recognition."));
        });
        return;
    }

    QString escapedPath = path;
    escapedPath.replace(QLatin1Char('\''), QStringLiteral("''"));
    const QString script = QStringLiteral(
        "$ErrorActionPreference = 'Stop'; "
        "$src = '%1'; "
        "$wav = $src; "
        "$tmp = ''; "
        "try { "
        "  if (-not $src.ToLowerInvariant().EndsWith('.wav')) { "
        "    $ff = Get-Command ffmpeg -ErrorAction SilentlyContinue; "
        "    if ($null -eq $ff) { exit 2 } "
        "    $tmp = [System.IO.Path]::Combine([System.IO.Path]::GetTempPath(), "
        "      ('tp_stt_' + [System.Guid]::NewGuid().ToString('N') + '.wav')); "
        "    & $ff.Source -y -loglevel error -i $src -ar 16000 -ac 1 $tmp; "
        "    if (-not (Test-Path -LiteralPath $tmp)) { exit 2 } "
        "    $wav = $tmp; "
        "  } "
        "  Add-Type -AssemblyName System.Speech; "
        "  $rec = New-Object System.Speech.Recognition.SpeechRecognitionEngine; "
        "  $rec.LoadGrammar((New-Object System.Speech.Recognition.DictationGrammar)); "
        "  $rec.SetInputToWaveFile($wav); "
        "  $lines = New-Object System.Collections.Generic.List[string]; "
        "  while ($true) { "
        "    $res = $rec.Recognize(); "
        "    if ($null -eq $res) { break } "
        "    if (-not [string]::IsNullOrWhiteSpace($res.Text)) { $lines.Add($res.Text.Trim()) } "
        "  } "
        "  $rec.Dispose(); "
        "  [Console]::OutputEncoding = [System.Text.Encoding]::UTF8; "
        "  Write-Output ($lines -join ' '); "
        "} catch { exit 3 } finally { "
        "  if ($tmp -ne '' -and (Test-Path -LiteralPath $tmp)) { "
        "    Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue "
        "  } "
        "}")
        .arg(escapedPath);

    m_process = new QProcess(this);
    connect(m_process, &QProcess::errorOccurred, this, [self, gen](QProcess::ProcessError) {
        if (!self || !self->m_active || self->m_generation != gen)
            return;
        self->m_active = false;
        emit self->error(QStringLiteral("Speech recognition process failed."));
    });
    connect(m_process, &QProcess::finished, this,
            [self, gen](int exitCode, QProcess::ExitStatus status) {
                if (!self || !self->m_active || self->m_generation != gen)
                    return;
                self->m_active = false;
                QProcess *proc = self->m_process;
                self->m_process = nullptr;
                const QString text = proc
                    ? QString::fromUtf8(proc->readAllStandardOutput()).trimmed()
                    : QString();
                if (proc)
                    proc->deleteLater();
                if (status == QProcess::NormalExit && exitCode == 0 && !text.isEmpty())
                    emit self->recognized(text);
                else
                    emit self->error(QStringLiteral("No speech recognized."));
            });
    m_process->start(psExe, {QStringLiteral("-NoProfile"),
                             QStringLiteral("-NonInteractive"),
                             QStringLiteral("-Command"),
                             script});
#else
    Q_UNUSED(path);
    QTimer::singleShot(0, this, [self, gen] {
        if (!self || !self->m_active || self->m_generation != gen)
            return;
        self->m_active = false;
        emit self->error(QStringLiteral("Voice input is not available on this device."));
    });
#endif
}

void PlatformSpeechBackend::cancel()
{
    ++m_generation;
    m_active = false;
    if (g_androidCancel)
        g_androidCancel();
    if (m_process) {
        m_process->disconnect(this);
        if (m_process->state() != QProcess::NotRunning) {
            m_process->terminate();
            if (!m_process->waitForFinished(100))
                m_process->kill();
        }
        m_process->deleteLater();
        m_process = nullptr;
    }
}

ISpeechBackend *SpeechController::createPlatformBackend(QObject *parent)
{
    return new PlatformSpeechBackend(parent);
}

void SpeechController::setUsePlatformDefault(bool enabled)
{
    g_usePlatformDefault = enabled;
}

SpeechController::SpeechController(QObject *parent)
    : SpeechController(nullptr, 30000, parent)
{
}

SpeechController::SpeechController(ISpeechBackend *backend, int timeoutMs, QObject *parent)
    : ISpeechController(parent)
    , m_backend(backend)
    , m_watchdogMs(timeoutMs)
{
    if (!m_backend) {
        const bool isShippedApp =
            g_usePlatformDefault
            || QCoreApplication::applicationName() == QLatin1String("Are We There Yet");
        if (isShippedApp)
            m_backend = new PlatformSpeechBackend(this);
        else
            m_backend = new NullSpeechBackend(this);
    }
    m_watchdog.setSingleShot(true);
    connect(&m_watchdog, &QTimer::timeout, this, &SpeechController::onWatchdogTimeout);
    bindBackend();
}

SpeechController::~SpeechController() = default;

void SpeechController::bindBackend()
{
    if (!m_backend)
        return;
    connect(m_backend, &ISpeechBackend::recognized,
            this, &SpeechController::onBackendRecognized);
    connect(m_backend, &ISpeechBackend::error,
            this, &SpeechController::onBackendError);
}

bool SpeechController::available() const
{
    return m_backend && m_backend->available();
}

bool SpeechController::listening() const
{
    return m_listening;
}

bool SpeechController::tryAcquire(const QString &ownerId)
{
    if (ownerId.isEmpty())
        return false;
    if (m_ownerId.isEmpty()) {
        m_ownerId = ownerId;
        return true;
    }
    if (m_ownerId == ownerId)
        return true; // idempotent
    // Conflict: false only — do not emit error(). error() is broadcast and
    // would make the current owner's handlers release/end their session.
    return false;
}

void SpeechController::release(const QString &ownerId)
{
    if (m_ownerId.isEmpty() || m_ownerId != ownerId)
        return;
    cancelListenOnly();
    m_ownerId.clear();
}

void SpeechController::cancelListenOnly()
{
    if (m_backend)
        m_backend->cancel();
    setListening(false);
}

void SpeechController::setListening(bool value)
{
    if (m_listening == value)
        return;
    m_listening = value;
    if (value)
        m_watchdog.start(m_watchdogMs);
    else
        m_watchdog.stop();
    emit listeningChanged();
}

void SpeechController::onWatchdogTimeout()
{
    if (!m_listening)
        return;
    if (m_backend)
        m_backend->cancel();
    setListening(false);
    emit error(QStringLiteral("Voice input timed out."));
}

void SpeechController::onBackendRecognized(const QString &text)
{
    if (!m_listening)
        return;
    setListening(false);
    emit recognized(text);
}

void SpeechController::onBackendError(const QString &message)
{
    if (!m_listening)
        return;
    setListening(false);
    emit error(message);
}

void SpeechController::startListening()
{
    startListeningWithPrompt(QString());
}

void SpeechController::startListeningWithPrompt(const QString &prompt)
{
    Q_UNUSED(prompt);
    if (m_ownerId.isEmpty()) {
        emit error(QStringLiteral("Voice input has no active session owner."));
        return;
    }
    // Same-owner re-entry while listening remains a silent no-op.
    if (m_listening)
        return;
    if (!m_backend || !m_backend->available()) {
        emit error(QStringLiteral("Voice input is not available on this device."));
        return;
    }
    setListening(true);
    // Live mic: prompt is advisory only. File takes use startListeningFile.
    m_backend->start(QString());
}

void SpeechController::startListeningFile(const QString &absolutePath)
{
    if (m_ownerId.isEmpty()) {
        emit error(QStringLiteral("Voice input has no active session owner."));
        return;
    }
    if (m_listening)
        return;
    if (!m_backend || !m_backend->available()) {
        emit error(QStringLiteral("Voice input is not available on this device."));
        return;
    }
    const QFileInfo info(absolutePath);
    if (absolutePath.isEmpty() || !info.isAbsolute()) {
        emit error(QStringLiteral("Voice file path must be absolute."));
        return;
    }
    if (!info.exists() || !info.isFile()) {
        emit error(QStringLiteral("Voice file is missing."));
        return;
    }
    setListening(true);
    m_backend->start(info.absoluteFilePath());
}

void SpeechController::cancelListening()
{
    // Owner retained (Owned, not Free) until release().
    cancelListenOnly();
}
