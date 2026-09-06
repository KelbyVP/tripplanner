#include "capture/QtLocationSource.h"

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/private/qandroidextras_p.h>
#endif

void QtLocationSource::refresh() const
{
    if (m_tried)
        return;
    m_tried = true;
#ifdef Q_OS_ANDROID
    QJniObject ctx = QtAndroidPrivate::context();
    if (!ctx.isValid())
        return;
    QJniObject name = QJniObject::fromString(QStringLiteral("location"));
    QJniObject lm = ctx.callObjectMethod(
        "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
        name.object<jstring>());
    if (!lm.isValid())
        return;
    QJniEnvironment env;
    const char *providers[] = {"gps", "network"};
    for (const char *p : providers) {
        QJniObject provider = QJniObject::fromString(QString::fromLatin1(p));
        QJniObject loc = lm.callObjectMethod(
            "getLastKnownLocation",
            "(Ljava/lang/String;)Landroid/location/Location;",
            provider.object<jstring>());
        if (env.checkAndClearExceptions() || !loc.isValid())
            continue;
        CaptureCoords c;
        c.lat = loc.callMethod<jdouble>("getLatitude");
        c.lon = loc.callMethod<jdouble>("getLongitude");
        if (env.checkAndClearExceptions())
            continue;
        m_coords = c;
        m_accuracyM = loc.callMethod<jfloat>("getAccuracy");
        // The Location object's time field is deliberately never read here.
        // W5, struck 2026-09-06: Android fills it from the system clock and Qt
        // exposes no raw GNSS clock, so the value would confirm the wall clock
        // against itself. Reading it at all is what let a copy be filed as
        // corroboration. tst_clock_anchor::noCapturePathCanSetGnssTrust fails
        // on the accessor's name appearing anywhere in this file.
        env.checkAndClearExceptions();
        return;
    }
#else
    return;
#endif
}

std::optional<CaptureCoords> QtLocationSource::coords() const
{
    refresh();
    return m_coords;
}

double QtLocationSource::accuracyM() const
{
    refresh();
    return m_accuracyM;
}

QString QtLocationSource::placeName() const
{
    return {};
}
