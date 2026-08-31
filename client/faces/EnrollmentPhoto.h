#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

/// Capture bytes. Distinct from EnrollmentPhoto so a take cannot enroll (K35).
struct CaptureMedia {
    QByteArray bytes;
};

/// A person's own enrollment photo after embedding. Does not convert from a capture.
struct EnrollmentPhoto {
    QVector<float> embedding;
    QString model;
};
