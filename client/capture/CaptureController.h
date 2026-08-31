#pragma once

#include "capture/CaptureClock.h"
#include "capture/CaptureIndex.h"
#include "capture/CaptureSources.h"
#include "capture/DayShortlist.h"
#include "capture/LibraryScanner.h"
#include "capture/MediaImport.h"
#include "platform/IPlatformServices.h"

#include <QAbstractListModel>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>

class FaceIndex;
class ISpeechController;

/// Reverse-chronological visible capture rows for CaptureScreen.
class CaptureRecentModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        KindRole = Qt::UserRole + 1,
        PathRole,
        WallAtRole,
        IdRole,
        DayDateRole
    };

    explicit CaptureRecentModel(QObject *parent = nullptr);

    void setRows(const QVector<CaptureRecord> &rows);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<CaptureRecord> m_rows;
};

class CaptureController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Capture)
    QML_SINGLETON

    Q_PROPERTY(QString toast READ toast NOTIFY toastChanged)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(QString quality READ quality WRITE setQuality NOTIFY qualityChanged)
    Q_PROPERTY(bool voiceLocked READ voiceLocked NOTIFY stateChanged)
    Q_PROPERTY(bool cameraOpen READ cameraOpen NOTIFY stateChanged)
    Q_PROPERTY(int clipRemainS READ clipRemainS NOTIFY clipRemainSChanged)
    Q_PROPERTY(double level READ level NOTIFY levelChanged)
    Q_PROPERTY(QAbstractItemModel *recentModel READ recentModel CONSTANT)
    Q_PROPERTY(QString backLabel READ backLabel CONSTANT)
    Q_PROPERTY(bool importOpen READ importOpen NOTIFY importOpenChanged)
    Q_PROPERTY(QString shortlistConfidence READ shortlistConfidence NOTIFY shortlistChanged)
    Q_PROPERTY(QString shortlistReason READ shortlistReason NOTIFY shortlistChanged)
    Q_PROPERTY(QString useForNext7 READ useForNext7 CONSTANT)
    Q_PROPERTY(QStringList shortlistChips READ shortlistChips NOTIFY shortlistChanged)
    Q_PROPERTY(int shortlistChipCount READ shortlistChipCount NOTIFY shortlistChanged)
    Q_PROPERTY(QStringList shortlistPlainDays READ shortlistPlainDays NOTIFY shortlistChanged)
    Q_PROPERTY(bool shortlistPreselected READ shortlistPreselected NOTIFY shortlistChanged)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit CaptureController(QObject *parent);

    static CaptureController *instance();
    static CaptureController *create(QQmlEngine *engine, QJSEngine *scriptEngine);
    /// Tests inject a temp AppData stand-in so create() does not load the
    /// developer capture store. Empty restores AppDataLocation.
    static void setProductionRootForTest(const QString &root);

    QString toast() const;
    QString state() const;
    QString mode() const;
    void setMode(const QString &mode);
    QString quality() const;
    void setQuality(const QString &quality);
    bool voiceLocked() const;
    bool cameraOpen() const;
    int clipRemainS() const;
    double level() const;
    QAbstractItemModel *recentModel() const;
    QString backLabel() const;
    bool importOpen() const;
    QString shortlistConfidence() const;
    QString shortlistReason() const;
    QString useForNext7() const;
    QStringList shortlistChips() const;
    int shortlistChipCount() const;
    QStringList shortlistPlainDays() const;
    bool shortlistPreselected() const;

    Q_INVOKABLE void startVoice();
    Q_INVOKABLE void stopVoice();
    Q_INVOKABLE void lockVoice();
    Q_INVOKABLE void openCamera();
    Q_INVOKABLE void closeCamera();
    Q_INVOKABLE void takePhoto();
    Q_INVOKABLE void startVideo();
    Q_INVOKABLE void stopVideo();
    Q_INVOKABLE void setVideoOutput(QObject *output);
    Q_INVOKABLE void openImport();
    Q_INVOKABLE void closeImport();
    Q_INVOKABLE void importPhotos();
    void drain(); // no-op unless traveler session; never from save
    void setDayStamp(const DayStamp &stamp);
    void setSources(MediaSource *, ClockSource *,
                    LocationSource *, StorageSource *);
    void setProductionMedia(MediaSource *media);
    void setIndex(CaptureIndex *); // not owned
    void setFaceIndex(FaceIndex *); // not owned
    void setSpeech(ISpeechController *); // not owned
    void indexIdle();

    void setAppStatePath(const QString &path);
    void setMediaRoot(const QString &root);
    void setPlatform(IPlatformServices *platform);
    void setPicker(PhotoPicker *picker); // not owned
    void setScanner(LibraryScanner *scanner); // not owned
    void setScanState(ScanState *state); // not owned
    void setEye(EyeState *eye); // not owned
    void setTripWindow(const TripWindow &trip);
    void scanOnOpen();
    void notePositionFix();

signals:
    void toastChanged();
    void stateChanged();
    void modeChanged();
    void qualityChanged();
    void clipRemainSChanged();
    void levelChanged();
    void importOpenChanged();
    void shortlistChanged();

private:
    void wireProduction();
    void setToast(const QString &text);
    void setState(const QString &state);
    bool storageRefused(qint64 bytes);
    bool firstUseDone() const;
    void persistFirstUse();
    bool commitTake(const QString &kind, const QByteArray &bytes);
    void requestTranscript(const QString &id, const QString &path);
    void onSpeechRecognized(const QString &text);
    void onSpeechError(const QString &message);
    void refreshRecent();
    QString deviceId() const;
    void onCaptureTick();
    void finishHarvest(const QByteArray &bytes);
    void warnStorageIfNeeded();
    bool storageRefusedVideo();
    void applyImport(const QVector<PickedPhoto> &photos);
    void writeClockAnchor(const QString &trustedSource, qint64 trustedMs,
                          qint64 uncertaintyMs);
    void applyShortlist(const DayShortlist &sl);
    void rankScanOffers(const QVector<ScanOffer> &offers);

    CaptureRecentModel m_recent;
    CaptureIndex *m_index{nullptr};
    FaceIndex *m_faceIndex{nullptr};
    ISpeechController *m_speech{nullptr};
    QString m_pendingTranscriptId;
    MediaSource *m_productionMedia{nullptr};
    MediaSource *m_media{nullptr};
    ClockSource *m_clock{nullptr};
    LocationSource *m_location{nullptr};
    StorageSource *m_storage{nullptr};
    IPlatformServices *m_platform{nullptr};
    DayStamp m_stamp;
    QString m_appStatePath;
    QString m_mediaRoot;
    QString m_toast;
    QString m_state{QStringLiteral("idle")};
    QString m_mode{QStringLiteral("photo")};
    QString m_quality{QStringLiteral("smooth")};
    bool m_voiceLocked{false};
    bool m_cameraOpen{false};
    bool m_importOpen{false};
    PhotoPicker *m_picker{nullptr};
    LibraryScanner *m_scanner{nullptr};
    ScanState *m_scanState{nullptr};
    EyeState *m_eye{nullptr};
    TripWindow m_trip;
    int m_clipRemainS{0};
    QDateTime m_clipStart;
    bool m_clipAutoStopped{false};
    bool m_wired{false};
    QTimer m_tick;
    double m_emittedLevel{0};
    int m_saveTicks{0};
    QString m_saveKind;
    QString m_afterSave;
    QString m_shortlistConfidence;
    QString m_shortlistReason;
    QStringList m_shortlistChips;
    QStringList m_shortlistPlainDays;
    bool m_shortlistPreselected{false};
};
