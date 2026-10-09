#pragma once

#include <QDebug>
#include <QElapsedTimer>
#include <QString>

class StartupClock {
public:
    static StartupClock& instance() {
        static StartupClock s_instance;
        return s_instance;
    }

    void start() {
        m_timer.start();
    }

    qint64 elapsed() const {
        return m_timer.elapsed();
    }

    void mark(const QString& milestone) {
        const qint64 ms = elapsed();
        qInfo("[PERF_STARTUP] Milestone %s: %lld ms", qUtf8Printable(milestone), ms);
    }

    void markFirstFrame() {
        const qint64 ms = elapsed();
        qInfo("[PERF_STARTUP] TTFF (Time-To-First-Frame): %lld ms", ms);
    }

private:
    StartupClock() {
        m_timer.start();
    }
    QElapsedTimer m_timer;
};
