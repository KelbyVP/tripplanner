#pragma once

#include "capture/DriveTransport.h"

#include <QByteArray>
#include <QString>

#include <functional>
#include <memory>

// The file-read half of a Drive upload. It opens the capture on a worker
// thread and posts the multipart body back to the transport.
class DriveReadWorker
{
public:
    using Deliver = std::function<void(const DriveBackupTarget &target, bool opened,
                                       const QByteArray &multipart,
                                       const std::function<void(bool)> &done)>;

    explicit DriveReadWorker(Deliver deliver);
    ~DriveReadWorker();

    void enqueue(const DriveBackupTarget &target, const CaptureRecord &row,
                 const QString &absolutePath, const std::function<void(bool)> &done);
    bool stopped();

private:
    void loop();

    struct State;
    // Shared with the delivery queued on the application, which can outlive this
    // worker: it must find the stop flag set, never freed memory.
    std::shared_ptr<State> m_state;
};
