#pragma once

#include "capture/CaptureSession.h"
#include "capture/ClockSource.h"
#include "capture/LocationSource.h"
#include "capture/MediaSource.h"
#include "capture/StorageSource.h"
#include "capture/MediaImport.h"
#include "capture/ScanSession.h"
#include "media/IFaceIndexer.h"

#include <QAbstractItemModel>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QTimer>
#include <QVector>

#include <optional>

class ISpeechController;

class CaptureController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Capture)
    QML_SINGLETON

    Q_PROPERTY(QString toast READ toast NOTIFY toastChanged)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(QString quality READ quality WRITE setQuality NOTIFY qualityChanged)
    Q_PROPERTY(QString facing READ facing WRITE setFacing NOTIFY facingChanged)
    Q_PROPERTY(QString lastStillUrl READ lastStillUrl NOTIFY lastStillUrlChanged)
    Q_PROPERTY(bool voiceLocked READ voiceLocked NOTIFY stateChanged)
    Q_PROPERTY(bool cameraOpen READ cameraOpen NOTIFY stateChanged)
    Q_PROPERTY(int clipRemainS READ clipRemainS NOTIFY clipRemainSChanged)
    Q_PROPERTY(int voiceElapsedS READ voiceElapsedS NOTIFY voiceElapsedSChanged)
    Q_PROPERTY(double level READ level NOTIFY levelChanged)
    Q_PROPERTY(QAbstractItemModel *recentModel READ recentModel CONSTANT)
    Q_PROPERTY(QString backLabel READ backLabel CONSTANT)
    Q_PROPERTY(QString emptyLine READ emptyLine NOTIFY recentChanged)
    Q_PROPERTY(bool importOpen READ importOpen NOTIFY importOpenChanged)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit CaptureController(QObject *parent);

    static CaptureController *instance();
    static CaptureController *create(QQmlEngine *engine, QJSEngine *scriptEngine);
    /// Tests inject a temp AppData stand-in so create() does not load the
    /// developer capture store. Empty restores AppDataLocation.
    static void setProductionRootForTest(const QString &root);

    QString toast() const { return m_session.toast(); }
    QString state() const { return m_session.state(); }
    QString mode() const { return m_session.mode(); }
    void setMode(const QString &mode);
    QString quality() const { return m_session.quality(); }
    void setQuality(const QString &quality);
    QString facing() const { return m_session.facing(); }
    void setFacing(const QString &facing);
    QString lastStillUrl() const;
    bool voiceLocked() const { return m_session.voiceLocked(); }
    bool cameraOpen() const { return m_session.cameraOpen(); }
    int clipRemainS() const { return m_session.clipRemainS(); }
    int voiceElapsedS() const { return m_session.voiceElapsedS(); }
    double level() const { return m_session.level(); }
    QAbstractItemModel *recentModel() const;
    QString backLabel() const;
    QString emptyLine() const;
    bool importOpen() const;
    QVector<ScanOffer> rankedOffers() const;

    Q_INVOKABLE void startVoice() { m_session.startVoice(); }
    Q_INVOKABLE void stopVoice() { m_session.stopVoice(); }
    Q_INVOKABLE void lockVoice() { m_session.lockVoice(); }
    Q_INVOKABLE void openCamera() { m_session.openCamera(); }
    Q_INVOKABLE void closeCamera() { m_session.closeCamera(); }
    Q_INVOKABLE void takePhoto() { m_session.takePhoto(); }
    Q_INVOKABLE void startVideo() { m_session.startVideo(); }
    Q_INVOKABLE void stopVideo() { m_session.stopVideo(); }
    Q_INVOKABLE void setVideoOutput(QObject *output);
    Q_INVOKABLE void openImport();
    Q_INVOKABLE void closeImport();
    Q_INVOKABLE void importPhotos();
    /// Gallery pick stamped to a Memories day (ISO date). Does not
    /// rewrite the Today-owned session day stamp.
    Q_INVOKABLE void importPhotosToDay(const QString &dayDate);
    void drain(); // no-op unless traveler session; never from save
    void setDayStamp(const DayStamp &stamp);
    void setSources(MediaSource *, ClockSource *,
                    LocationSource *, StorageSource *);
    void setProductionMedia(MediaSource *media);
    void setLocationSource(LocationSource *location); // not owned
    void setIndex(CaptureIndex *); // not owned
    CaptureIndex *index() const;
    LocationSource *locationSource() const { return m_productionLocation; }
    IFaceIndexer *faceIndex() const;
    ImportResult approve(const QString &key);
    void ensureProduction();
    void setFaceIndex(IFaceIndexer *); // not owned
    void setSpeech(ISpeechController *); // not owned
    void indexIdle();

    void setAppStatePath(const QString &path);
    void setMediaRoot(const QString &root);
    void setPlatform(IPlatformServices *platform);
    void setPicker(PhotoPicker *picker); // not owned
    void setScanner(LibraryScanner *scanner); // not owned
    void setScanState(ScanState *state); // not owned
    void setEye(IEyeClassifier *eye); // not owned
    void setTripWindow(const TripWindow &trip);
    void scanOnOpen();
    // The first frame paints before a library walk. Tests hold the gate
    // closed with no window; release runs the walk that was waiting.
    static void deferStartupScan();
    static void holdStartupScanForTest(bool hold);
    static void cancelStartupHoldForTest();
    static void releaseStartupScan();
    static bool productionIndexLoading();
    void notePositionFix();

signals:
    void toastChanged();
    void stateChanged();
    void modeChanged();
    void qualityChanged();
    void facingChanged();
    void lastStillUrlChanged();
    void stillSaved();
    void clipRemainSChanged();
    void voiceElapsedSChanged();
    void levelChanged();
    void importOpenChanged();
    /// The take list gained or lost a row. `emptyLine` is the only
    /// thing that reads it: recentModel is CONSTANT, so a screen that
    /// binds the line needs a notification the model itself does not
    /// give it.
    void recentChanged();
    /// The deferred ledger read finished and index() is set. Memories and
    /// Drive wait for this; they used to read index() in the same turn as
    /// the first frame, and that pointer was still null.
    void productionIndexReady();
    void faceIndexChanged();

private:
    void wireProduction();
    void applyImport(const QVector<PickedPhoto> &photos);

    CaptureRecentModel m_recent;
    CaptureSession m_session;
    QString m_lastStillUrl;
    ScanSession *m_scan{nullptr};
    PhotoPicker *m_picker{nullptr};
    MediaSource *m_productionMedia{nullptr};
    LocationSource *m_productionLocation{nullptr};
    QTimer m_faceIdle;
    bool m_importOpen{false};
    /// One-shot stamp for importPhotosToDay → async Android deliver.
    std::optional<DayStamp> m_importStampOverride;
    bool m_wired{false};
};
