#pragma once

#include "capture/CaptureClock.h"
#include "capture/LibraryScanner.h"

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVector>

/// Library scan + per-offer shortlist. QML singleton Scan.
class ScanSession : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Scan)
    QML_SINGLETON

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit ScanSession(QObject *parent);

    static ScanSession *instance();
    static ScanSession *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    QVector<ScanOffer> offers() const;
    QString toast() const;
    Q_INVOKABLE void open();
    ImportResult approve(const QString &key);

    void setScanner(LibraryScanner *scanner);
    void setScanState(ScanState *state);
    void setIndex(CaptureIndex *index);
    void setMediaRoot(const QString &root);
    void setPlatform(IPlatformServices *platform);
    void setStorage(StorageSource *storage);
    void setClock(ClockSource *clock);
    void setTripWindow(const TripWindow &trip);
    TripWindow tripWindow() const;
    void setEye(EyeState *eye);
    void setDayStamp(const DayStamp &stamp);

private:
    void rankScanOffers(QVector<ScanOffer> offers);
    void writeClockAnchor(const QString &trustedSource, qint64 trustedMs,
                          qint64 uncertaintyMs);
    QString deviceId() const;

    LibraryScan m_scan;
    CaptureIndex *m_index{nullptr};
    IPlatformServices *m_platform{nullptr};
    ClockSource *m_clock{nullptr};
    DayStamp m_stamp;
    TripWindow m_trip;
    QVector<ScanOffer> m_rankedOffers;
};
