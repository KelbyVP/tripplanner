#pragma once

#include <QCoreApplication>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QSemaphore>
#include <QThreadPool>

#include <atomic>
#include <functional>
#include <memory>

/// The one place ONNX inference is moved off the thread that asked for it.
///
/// Screening and face backends expose synchronous seams (IScreenBackend and
/// FaceDetector/FaceEmbedder), so the work runs on the global QThreadPool and
/// the caller waits on a semaphore - the same shape QtScreenMedia uses, and
/// no nested QEventLoop (TDD 01 Phase 3 item 15 / C7).
///
/// Cancellation is a shared atomic flag rather than a pointer to the backend:
/// a backend destroyed on another thread flips the flag and the worker keeps
/// the state alive through a shared_ptr, so a late completion can never touch
/// freed memory. Asynchronous delivery additionally captures a
/// shared_ptr<QPointer<OnnxTaskRunner>> built on the owner thread; the worker
/// only posts to qApp, and the queued lambda checks the QPointer on the owner
/// thread where QObject destruction clears it.
class OnnxTaskRunner : public QObject
{
public:
    using CancelToken = std::shared_ptr<std::atomic<bool>>;

    explicit OnnxTaskRunner(QObject *parent = nullptr)
        : QObject(parent)
        , m_cancel(std::make_shared<std::atomic<bool>>(false))
    {
    }

    ~OnnxTaskRunner() override
    {
        cancel();
    }

    static CancelToken makeCancelToken()
    {
        return std::make_shared<std::atomic<bool>>(false);
    }

    static bool isCancelled(const CancelToken &token)
    {
        return token && token->load(std::memory_order_acquire);
    }

    /// Runs `work` on a pool thread and blocks until it finishes. `false` means
    /// the token was already cancelled and the work was skipped. The semaphore
    /// gives the caller a happens-before edge over everything `work` wrote.
    static bool runAndWait(const CancelToken &cancel,
                           const std::function<void()> &work)
    {
        if (!work)
            return false;
        if (isCancelled(cancel))
            return false;
        QSemaphore done;
        bool ran = false;
        QThreadPool::globalInstance()->start([&, cancel]() {
            if (isCancelled(cancel)) {
                done.release();
                return;
            }
            ran = true;
            work();
            done.release();
        });
        done.acquire();
        return ran;
    }

    /// Starts `work` on the pool and queues `delivered` on the application
    /// thread only while this runner is still alive and not cancelled.
    bool startAsync(const std::function<void()> &work,
                    const std::function<void()> &delivered = {})
    {
        if (m_cancel->load(std::memory_order_acquire))
            return false;
        auto guard = std::make_shared<QPointer<OnnxTaskRunner>>(this);
        auto cancel = m_cancel;
        QThreadPool::globalInstance()->start([guard, cancel, work, delivered]() {
            if (cancel->load(std::memory_order_acquire))
                return;
            if (work)
                work();
            QCoreApplication *app = QCoreApplication::instance();
            if (!app)
                return;
            QMetaObject::invokeMethod(app, [guard, cancel, delivered]() {
                if (!*guard || cancel->load(std::memory_order_acquire))
                    return;
                if (delivered)
                    delivered();
            }, Qt::QueuedConnection);
        });
        return true;
    }

    void cancel()
    {
        if (m_cancel)
            m_cancel->store(true, std::memory_order_release);
    }

    CancelToken cancellationToken() const { return m_cancel; }

private:
    CancelToken m_cancel;
};
