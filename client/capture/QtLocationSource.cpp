#include "capture/QtLocationSource.h"

#include "AndroidIds.h"

#include <QMutexLocker>

#include <thread>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/private/qandroidextras_p.h>
#endif

namespace {

#ifdef Q_OS_ANDROID
QString geocodePlace(double lat, double lon)
{
    QJniEnvironment env;
    const QJniObject ctx = QtAndroidPrivate::context();
    if (!ctx.isValid())
        return {};
    QJniObject geocoder("android/location/Geocoder",
                        "(Landroid/content/Context;)V", ctx.object());
    if (!geocoder.isValid())
        return {};
    const QJniObject list = geocoder.callObjectMethod(
        "getFromLocation", "(DDI)Ljava/util/List;", lat, lon, jint(1));
    if (env.checkAndClearExceptions() || !list.isValid()
        || list.callMethod<jboolean>("isEmpty"))
        return {};
    const QJniObject addr = list.callObjectMethod("get", "(I)Ljava/lang/Object;", jint(0));
    if (!addr.isValid() || env.checkAndClearExceptions())
        return {};
    const auto part = [](const QJniObject &o, const char *method) {
        const QJniObject s = o.callObjectMethod(method, "()Ljava/lang/String;");
        return s.isValid() ? s.toString().trimmed() : QString();
    };
    const QString locality = part(addr, "getLocality");
    const QString area = part(addr, "getAdminArea");
    const QString feature = part(addr, "getFeatureName");
    if (!locality.isEmpty() && !area.isEmpty())
        return locality + QStringLiteral(", ") + area;
    if (!locality.isEmpty())
        return locality;
    if (!area.isEmpty())
        return area;
    return feature;
}
#endif

} // namespace

void QtLocationSource::refresh() const
{
    if (m_coords.has_value())
        return;
#ifdef Q_OS_ANDROID
    const QString fine = QStringLiteral("android.permission.ACCESS_FINE_LOCATION");
    const QString coarse = QStringLiteral("android.permission.ACCESS_COARSE_LOCATION");
    auto fineState = QtAndroidPrivate::checkPermission(fine).result();
    if (fineState != QtAndroidPrivate::Authorized)
        fineState = QtAndroidPrivate::requestPermission(fine).result();
    if (fineState != QtAndroidPrivate::Authorized) {
        auto coarseState = QtAndroidPrivate::checkPermission(coarse).result();
        if (coarseState != QtAndroidPrivate::Authorized)
            coarseState = QtAndroidPrivate::requestPermission(coarse).result();
        if (coarseState != QtAndroidPrivate::Authorized)
            return;
    }
    const QJniObject ctx = QtAndroidPrivate::context();
    if (!ctx.isValid())
        return;
    QJniEnvironment env;
    const QJniObject loc = QJniObject::callStaticObjectMethod(
        TP_ANDROID_PACKAGE_JNI "/GpsFix", "lastKnown",
        "(Landroid/content/Context;)Landroid/location/Location;",
        ctx.object());
    if (env.checkAndClearExceptions() || !loc.isValid())
        return;
    CaptureCoords c;
    c.lat = loc.callMethod<jdouble>("getLatitude");
    c.lon = loc.callMethod<jdouble>("getLongitude");
    if (env.checkAndClearExceptions())
        return;
    m_coords = c;
    m_accuracyM = loc.callMethod<jfloat>("getAccuracy");
    env.checkAndClearExceptions();
    schedulePlaceLookup(c.lat, c.lon);
#else
    return;
#endif
}

QtLocationSource::~QtLocationSource()
{
    if (m_placeThread.joinable())
        m_placeThread.join();
}

void QtLocationSource::schedulePlaceLookup(double lat, double lon) const
{
    {
        QMutexLocker lock(&m_placeLock);
        if (m_placeStarted || !m_placeName.isEmpty())
            return;
        m_placeStarted = true;
    }
    // The place lookup is a network call. It used to run on the UI thread,
    // after a four-second wait for a fix the UI thread could not deliver.
    // The worker writes this object, so destruction waits for it.
    if (m_placeThread.joinable())
        m_placeThread.join();
    m_placeThread = std::thread([this, lat, lon] {
        const QString place = lookupPlace(lat, lon);
        QMutexLocker lock(&m_placeLock);
        if (place.isEmpty())
            m_placeStarted = false;
        else
            m_placeName = place;
    });
}

QString QtLocationSource::lookupPlace(double lat, double lon) const
{
#ifdef Q_OS_ANDROID
    return geocodePlace(lat, lon);
#else
    Q_UNUSED(lat);
    Q_UNUSED(lon);
    return {};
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
    refresh();
    QMutexLocker lock(&m_placeLock);
    return m_placeName;
}
