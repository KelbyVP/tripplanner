#pragma once

#include <QObject>
#include <QString>
#include <QThread>

class FaceProbeWorker : public QThread {
    Q_OBJECT
public:
    explicit FaceProbeWorker(QObject *parent = nullptr);
    ~FaceProbeWorker() override;

    void run() override;

signals:
    void probeFinished(bool ok, const QString &reason);
};

void tpRunFaceProbeAsync(QObject *parent = nullptr);
