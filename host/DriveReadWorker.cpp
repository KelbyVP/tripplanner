#include "DriveReadWorker.h"

#include "DriveOAuth.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QMutex>
#include <QThread>
#include <QWaitCondition>

#include <thread>

namespace {

struct DriveReadJob {
    DriveBackupTarget target;
    CaptureRecord row;
    QString absolutePath;
    std::function<void(bool)> done;
};

} // namespace

struct DriveReadWorker::State {
    QMutex mutex;
    QWaitCondition proceed;
    QList<DriveReadJob> jobs;
    bool reading{false};
    bool stop{false};
    bool delivered{false};
    Deliver deliver;
    std::thread thread;
};

DriveReadWorker::DriveReadWorker(Deliver deliver)
    : m_state(std::make_shared<State>())
{
    m_state->deliver = std::move(deliver);
}

DriveReadWorker::~DriveReadWorker()
{
    {
        QMutexLocker lock(&m_state->mutex);
        m_state->stop = true;
        m_state->jobs.clear();
        m_state->delivered = true;
        m_state->proceed.wakeAll();
    }
    if (m_state->thread.joinable())
        m_state->thread.join();
}

bool DriveReadWorker::stopped()
{
    QMutexLocker lock(&m_state->mutex);
    return m_state->stop;
}

void DriveReadWorker::enqueue(const DriveBackupTarget &target, const CaptureRecord &row,
                              const QString &absolutePath, const std::function<void(bool)> &done)
{
    DriveReadJob job;
    job.target = target;
    job.row = row;
    job.absolutePath = absolutePath;
    job.done = done;
    bool start = false;
    {
        QMutexLocker lock(&m_state->mutex);
        if (m_state->stop)
            return;
        m_state->jobs.append(std::move(job));
        start = !m_state->reading;
        if (start)
            m_state->reading = true;
    }
    if (!start)
        return;

    if (m_state->thread.joinable())
        m_state->thread.join();
    m_state->thread = std::thread([this]() { loop(); });
}

void DriveReadWorker::loop()
{
    for (;;) {
        DriveReadJob job;
        {
            QMutexLocker lock(&m_state->mutex);
            if (m_state->stop || m_state->jobs.isEmpty()) {
                m_state->reading = false;
                return;
            }
            job = m_state->jobs.takeFirst();
            m_state->delivered = false;
        }

        bool opened = false;
        QByteArray multipart;
        QFile file(job.absolutePath);
        if (file.open(QIODevice::ReadOnly)) {
            const QByteArray bytes = file.readAll();
            opened = true;
            multipart = driveUploadBody(QFileInfo(job.absolutePath).fileName(),
                                        job.target.folderId, job.row.mime, bytes);
        }

        const DriveBackupTarget target = job.target;
        const std::function<void(bool)> done = job.done;
        QCoreApplication *app = QCoreApplication::instance();
        if (!app) {
            if (done)
                done(false);
            QMutexLocker mark(&m_state->mutex);
            m_state->delivered = true;
        } else {
            // The state is captured by ownership, not through `this`: the
            // destructor stops and joins this thread, the transport then frees
            // the worker, and only afterwards does the queued call run.
            const std::shared_ptr<State> state = m_state;
            QMetaObject::invokeMethod(
                app,
                [state, target, opened, multipart, done]() {
                    Deliver deliver;
                    {
                        QMutexLocker lock(&state->mutex);
                        if (state->stop) {
                            state->delivered = true;
                            state->proceed.wakeAll();
                            return;
                        }
                        deliver = state->deliver;
                    }
                    if (deliver)
                        deliver(target, opened, multipart, done);
                    QMutexLocker lock(&state->mutex);
                    state->delivered = true;
                    state->proceed.wakeAll();
                },
                Qt::QueuedConnection);
        }
        QMutexLocker lock(&m_state->mutex);
        while (!m_state->delivered && !m_state->stop)
            m_state->proceed.wait(&m_state->mutex);
    }
}
