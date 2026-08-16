#pragma once

#include <QImage>

/// Person's own enrollment still. A distinct type so a capture cannot feed compute().
struct EnrollmentPhoto {
    QImage image;
};
