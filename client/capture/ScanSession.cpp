#include "capture/ScanSession.h"

#include "capture/ClockAnchor.h"
#include "capture/DayShortlist.h"

#include <QDateTime>
#include <QFileInfo>
#include <QQmlEngine>

namespace {

NeedsDayItem offerToNeedsItem(const ScanOffer &o, const QString &device)
{
    NeedsDayItem item;
    item.id = o.key;
    const qint64 utc = o.instant.utc.toMSecsSinceEpoch();
    item.utcMs = utc;
    item.offsetSource = o.instant.offsetSource;
    item.mediaRung = o.instant.rung;
    item.selfDating = o.instant.rung.startsWith(QLatin1Char('A'))
        && o.instant.rung != QLatin1String("A3")
        && o.instant.rung != QLatin1String("A4");
    item.generationAdded = o.item.generationAdded;
    item.deviceLocalId = device;
    item.cameraWritten = true;
    item.directory = QFileInfo(o.item.relativePath).path();
    item.hasGps = o.instant.rung == QLatin1String("A2");
    item.gpsUtcMs = item.hasGps ? utc : 0;
    const qint64 altMs = o.instant.hasAlt ? o.instant.altUtc.toMSecsSinceEpoch() : 0;
    item.wallMs = item.hasGps
        ? gpsSessionWallMs(utc, o.item.dateTakenMs, altMs, o.instant.hasAlt)
        : (o.item.dateTakenMs > 0 ? o.item.dateTakenMs : utc);
    return item;
}

} // namespace

ScanSession::ScanSession(QObject *parent)
    : QObject(parent)
{
}

ScanSession *ScanSession::instance()
{
    static ScanSession *const scan = new ScanSession(nullptr);
    return scan;
}

ScanSession *ScanSession::create(QQmlEngine *, QJSEngine *)
{
    ScanSession *scan = instance();
    QQmlEngine::setObjectOwnership(scan, QQmlEngine::CppOwnership);
    return scan;
}

QVector<ScanOffer> ScanSession::offers() const
{
    return m_rankedOffers;
}

QString ScanSession::toast() const
{
    return m_scan.toast();
}

void ScanSession::setScanner(LibraryScanner *scanner)
{
    m_scan.setScanner(scanner);
}

void ScanSession::setScanState(ScanState *state)
{
    m_scan.setState(state);
}

void ScanSession::setIndex(CaptureIndex *index)
{
    m_index = index;
    m_scan.setIndex(index);
}

void ScanSession::setMediaRoot(const QString &root)
{
    m_scan.setMediaRoot(root);
}

void ScanSession::setPlatform(IPlatformServices *platform)
{
    m_platform = platform;
    m_scan.setPlatform(platform);
}

void ScanSession::setStorage(StorageSource *storage)
{
    m_scan.setStorage(storage);
}

void ScanSession::setClock(ClockSource *clock)
{
    m_clock = clock;
    m_scan.setClock(clock);
}

void ScanSession::setTripWindow(const TripWindow &trip)
{
    m_trip = trip;
    m_scan.setTrip(trip);
}

TripWindow ScanSession::tripWindow() const
{
    return m_trip;
}

void ScanSession::setEye(EyeState *eye)
{
    m_scan.setEye(eye);
}

void ScanSession::setDayStamp(const DayStamp &stamp)
{
    m_stamp = stamp;
}

QString ScanSession::deviceId() const
{
    if (m_platform)
        return m_platform->deviceId();
    return stubPlatformServices()->deviceId();
}

void ScanSession::writeClockAnchor(const QString &trustedSource, qint64 trustedMs,
                                   qint64 uncertaintyMs)
{
    if (!m_index)
        return;
    IPlatformServices *p = m_platform ? m_platform : stubPlatformServices();
    const QDateTime wall = m_clock ? m_clock->wallNow() : QDateTime::currentDateTime();
    const ClockAnchor a = sampleAnchor(*p, wall.toMSecsSinceEpoch(),
                                       wall.offsetFromUtc() / 60, m_stamp.shipOffsetMin,
                                       trustedMs, trustedSource, uncertaintyMs);
    m_index->appendClock(clockFromAnchor(a));
}

void ScanSession::rankScanOffers(QVector<ScanOffer> offers)
{
    m_rankedOffers = std::move(offers);
    if (!m_index)
        return;
    QVector<NeighbourDay> placed;
    QVector<NeedsDayItem> session;
    const QString device = deviceId();
    for (const ScanOffer &o : m_rankedOffers) {
        session.append(offerToNeedsItem(o, device));
        if (o.bind.needsDay || o.bind.dayDate.isEmpty())
            continue;
        NeighbourDay n;
        n.generationAdded = o.item.generationAdded;
        n.dayDate = o.bind.dayDate;
        n.dayId = o.bind.dayId;
        n.deviceLocalId = device;
        n.cameraWritten = true;
        n.placed = true;
        n.directory = QFileInfo(o.item.relativePath).path();
        placed.append(n);
    }
    const QVector<ClockAnchor> ancs = anchorsFromClocks(m_index->listClocks());
    for (ScanOffer &o : m_rankedOffers) {
        if (!o.bind.needsDay)
            continue;
        ShortlistInput in;
        in.item = offerToNeedsItem(o, device);
        in.anchors = ancs;
        in.trip = m_trip;
        in.neighbours = placed;
        in.sessionItems = session;
        in.scheduledJumpNights = scheduledJumpNights(m_trip);
        o.shortlist = rankNeedsDay(in);
    }
}

void ScanSession::open()
{
    writeClockAnchor(QStringLiteral("none"), 0, 0);
    const ScanGateResult gate = m_scan.open();
    Q_UNUSED(gate);
    rankScanOffers(m_scan.offers());
}

ImportResult ScanSession::approve(const QString &key)
{
    return m_scan.approve(key);
}
