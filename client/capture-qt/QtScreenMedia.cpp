#include "capture-qt/QtScreenMedia.h"

#include <QBuffer>
#include <QFileInfo>
#include <QImage>
#include <QMediaPlayer>
#include <QMetaObject>
#include <QSemaphore>
#include <QThread>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoSink>

#include <memory>

namespace {

// The whole clip, decoded or abandoned, inside this. A decoder that has not
// answered by now is a decoder this machine does not have, and the honest report
// of that is no frames - which holds the clip back (K3). An unbounded wait would
// hang the gallery on exactly the machines that cannot screen a clip at all.
constexpr int kClipBudgetMs = 8000;
// How long the worker gets to unwind after it is told to stop.
constexpr int kQuitBudgetMs = 2000;

/// The decode, and the only thing the two threads share. It is a shared_ptr so
/// that a worker which will not stop cannot outlive the state it is writing to:
/// the caller drops its reference and the worker keeps the last one.
struct DecodeState {
    QVector<int> times;
    QVector<QByteArray> frames;
    int next{0};
    bool started{false};
    bool settled{false};
    QSemaphore done;

    void fail()
    {
        if (settled)
            return;
        settled = true;
        frames.clear();
        done.release();
    }

    void succeed()
    {
        if (settled)
            return;
        settled = true;
        done.release();
    }
};

QByteArray encodeFrame(const QVideoFrame &frame)
{
    const QImage image = frame.toImage();
    if (image.isNull())
        return {};
    QByteArray out;
    QBuffer buffer(&out);
    if (!buffer.open(QIODevice::WriteOnly))
        return {};
    // The same quality the capture path writes a still at, so the classifier
    // sees a clip's frame the way it sees a photograph.
    if (!image.save(&buffer, "JPEG", 92))
        return {};
    return out;
}

/// Runs on the worker thread, which owns the player, the sink and its own event
/// loop. Nothing here re-enters the caller's loop: TDD 01 Phase 3 item 15 / C7
/// forbids a nested event loop in this tree, and pumping the caller's queue
/// inside a synchronous getter is exactly the shape that rule is about. A thread
/// that runs its own loop and is joined before the caller returns is not nested.
void startDecode(QObject *context, const std::shared_ptr<DecodeState> &state,
                 const QString &path)
{
    auto *player = new QMediaPlayer(context);
    auto *sink = new QVideoSink(context);
    player->setVideoSink(sink);

    auto seekNext = [player, state] {
        if (state->next >= state->times.size()) {
            state->succeed();
            return;
        }
        player->setPosition(state->times.at(state->next));
    };

    QObject::connect(sink, &QVideoSink::videoFrameChanged, context,
                     [state, seekNext](const QVideoFrame &frame) {
                         if (state->settled || !state->started
                             || state->next >= state->times.size())
                             return;
                         // Ignore empty flush frames emitted on pause or seek.
                         if (!frame.isValid())
                             return;
                         const int targetMs = state->times.at(state->next);
                         if (targetMs > 0 && frame.startTime() >= 0) {
                             const qint64 startMs = frame.startTime() / 1000;
                             const qint64 endMs = frame.endTime() >= 0
                                 ? (frame.endTime() / 1000)
                                 : (startMs + 100);
                             // Ignore pre-seek frames (such as frame 0) that arrive
                             // before the decoder reaches the requested seek window.
                             if (endMs + 150 < targetMs)
                                 return;
                         }
                         const QByteArray encoded = encodeFrame(frame);
                         if (encoded.isEmpty())
                             return;
                         state->frames.append(encoded);
                         ++state->next;
                         seekNext();
                     });

    QObject::connect(player, &QMediaPlayer::errorOccurred, context,
                     [state](QMediaPlayer::Error, const QString &) { state->fail(); });

    QObject::connect(player, &QMediaPlayer::mediaStatusChanged, context,
                     [player, state, seekNext](QMediaPlayer::MediaStatus status) {
                         if (state->settled)
                             return;
                         if (status == QMediaPlayer::InvalidMedia
                             || status == QMediaPlayer::NoMedia) {
                             state->fail();
                             return;
                         }
                         if (status != QMediaPlayer::LoadedMedia
                             && status != QMediaPlayer::BufferedMedia)
                             return;
                         // Guard initial media load so post-seek BufferedMedia
                         // transitions do not re-call seekNext() out of turn.
                         if (state->started)
                             return;
                         if (!player->hasVideo()) {
                             state->fail();
                             return;
                         }
                         state->started = true;
                         // Paused, never playing. Playing would decode every
                         // frame between the sample times, which is the cost
                         // K9's cadence exists to avoid.
                         player->pause();
                         seekNext();
                     });

    player->setSource(QUrl::fromLocalFile(path));
}

} // namespace

QVector<QByteArray> QtScreenMedia::frames(const QString &absolutePath,
                                          const QVector<int> &timesMs) const
{
    if (absolutePath.isEmpty() || timesMs.isEmpty())
        return {};
    if (!QFileInfo::exists(absolutePath))
        return {};

    auto state = std::make_shared<DecodeState>();
    state->times = timesMs;

    auto *worker = new QThread;
    auto *context = new QObject;
    context->moveToThread(worker);
    // The player and the sink are children of `context` and belong to the
    // worker. They must be destroyed there too: tearing down a QVideoSink from
    // another thread sends an event across threads and aborts. QThread runs the
    // deferred deletes of its own objects as it finishes, which is why this is
    // the one place the destruction is asked for.
    QObject::connect(worker, &QThread::finished, context, &QObject::deleteLater);
    worker->start();
    QMetaObject::invokeMethod(
        context, [context, state, absolutePath] { startDecode(context, state, absolutePath); },
        Qt::QueuedConnection);

    const bool answered = state->done.tryAcquire(1, kClipBudgetMs);
    worker->quit();
    if (!worker->wait(kQuitBudgetMs)) {
        // A worker that will not unwind is abandoned rather than destroyed:
        // deleting a running QThread aborts the process, and a leaked thread on
        // a machine whose decoder is wedged is the smaller fault. The shared
        // state outlives this call because the worker still holds a reference.
        return {};
    }
    delete worker;
    return answered ? state->frames : QVector<QByteArray>();
}
