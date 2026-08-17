#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QVector>

#include "CaptureClock.h"
#include "DayBinder.h"
#include "DayShortlist.h"
#include "LibraryScanner.h"
#include "MediaInstant.h"
#include "PhotoPicker.h"
#include "ScanProposal.h"
#include "ScanState.h"

class CaptureIndex;
class ClockSource;
class EyeState;
class IPlatformServices;
class ISpeechController;
class LocationSource;
class MediaSource;
class QTimer;
class RecentCaptureModel;
class StorageSource;

/// QML singleton Capture. Writes local files; drain stays idle.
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
    Q_PROPERTY(int clipRemainS READ clipRemainS NOTIFY clipRemainSChanged)
    Q_PROPERTY(double level READ level NOTIFY levelChanged)
    Q_PROPERTY(QAbstractItemModel *recentModel READ recentModel CONSTANT)
    Q_PROPERTY(QString shortlistWord READ shortlistWord NOTIFY shortlistChanged)
    Q_PROPERTY(QString shortlistReason READ shortlistReason NOTIFY shortlistChanged)
    Q_PROPERTY(QStringList shortlistDayIds READ shortlistDayIds NOTIFY shortlistChanged)
    Q_PROPERTY(bool shortlistPreselect READ shortlistPreselect NOTIFY shortlistChanged)
    Q_PROPERTY(QString useForNextLine READ useForNextLine NOTIFY shortlistChanged)

public:
    // No default argument: Qt would pick this over create() for the singleton.
    explicit CaptureController(QObject *parent);
    ~CaptureController() override;

    static CaptureController *create(QQmlEngine *engine, QJSEngine *scriptEngine);
    static CaptureController *instance();

    QString toast() const { return m_toast; }
    QString state() const { return m_state; }
    QString mode() const { return m_mode; }
    void setMode(const QString &mode);
    QString quality() const { return m_quality; }
    void setQuality(const QString &quality);
    bool voiceLocked() const { return m_voiceLocked; }
    int clipRemainS() const;
    double level() const;
    QAbstractItemModel *recentModel() const;

    Q_INVOKABLE void startVoice();
    Q_INVOKABLE void stopVoice();
    Q_INVOKABLE void lockVoice();
    Q_INVOKABLE void openCamera();
    Q_INVOKABLE void closeCamera();
    Q_INVOKABLE void takePhoto();
    Q_INVOKABLE void startVideo();
    Q_INVOKABLE void stopVideo();
    Q_INVOKABLE void requestImport();
    Q_INVOKABLE void scanOnOpen();
    Q_INVOKABLE void approveScan(const QString &itemId);
    Q_INVOKABLE void skipScan(const QString &itemId);
    Q_INVOKABLE void rankNeedsDay(const InstantInput &tags, qint64 itemWallMs,
                                  const QString &itemId = QString());
    QVector<ScanProposal> scanProposals() const;
    QString shortlistWord() const { return m_shortlist.word; }
    QString shortlistReason() const { return m_shortlist.reason; }
    QStringList shortlistDayIds() const;
    bool shortlistPreselect() const { return m_shortlist.preselect; }
    QString useForNextLine() const { return m_shortlist.useForNext; }
    bool promotionAllowed(const QString &id) const;
    void drain();
    void setDayStamp(const DayStamp &stamp);
    DayStamp dayStamp() const { return m_day; }
    void setSources(MediaSource *media, ClockSource *clock,
                    LocationSource *location, StorageSource *storage);
    void setIndex(CaptureIndex *index);
    void setPlatform(const IPlatformServices *platform);
    void setAppDataRoot(const QString &root);
    void setPhotoPicker(PhotoPicker *picker);
    void setSpeech(ISpeechController *speech);
    void setLibraryScanner(LibraryScanner *scanner);
    void setEyeState(EyeState *eyes);
    void setTripWindow(const TripWindow &window);
    TripWindow tripWindow() const;
    void setDayOffsets(const QVector<DayOffset> &days);
    QVector<DayOffset> dayOffsets() const;
    void setOccasionWindows(const QVector<OccasionWindow> &occasions);
    void rememberScanFolder(const QString &folder);
    void setConfirmations(const QVector<Confirmation> &pins);

signals:
    void toastChanged();
    void stateChanged();
    void modeChanged();
    void qualityChanged();
    void clipRemainSChanged();
    void levelChanged();
    void shortlistChanged();

private:
    bool refuseIfFull(bool forVideo);
    void warnIfTight();
    bool finishTake(const QString &kind);
    bool writeMedia(const QString &abs, const QByteArray &bytes) const;
    void markFirstUseDone();
    void loadAppState();
    void saveAppState() const;
    void refreshRecent();
    void setToast(const QString &text);
    void setState(const QString &state);
    void onPicked(const QVector<PickedMedia> &items);
    void onEnumerated(const QVector<LibraryItem> &items);
    QString scanStatePath() const;
    const LibraryItem *offeredItem(const QString &itemId) const;
    void startLevelPoll();
    void stopLevelPoll();
    void pollLevel();
    QString appStatePath() const;
    QString capturesRoot() const;

    MediaSource *m_media{nullptr};
    ClockSource *m_clock{nullptr};
    LocationSource *m_location{nullptr};
    StorageSource *m_storage{nullptr};
    CaptureIndex *m_index{nullptr};
    PhotoPicker *m_picker{nullptr};
    LibraryScanner *m_scanner{nullptr};
    EyeState *m_eyes{nullptr};
    ISpeechController *m_speech{nullptr};
    const IPlatformServices *m_platform{nullptr};
    RecentCaptureModel *m_recent{nullptr};
    DayStamp m_day;
    QDateTime m_startedUtc;
    QString m_appDataRoot;
    QString m_toast;
    QString m_state{QStringLiteral("idle")};
    QString m_mode{QStringLiteral("photo")};
    QString m_quality{QStringLiteral("smooth")};
    QString m_activeKind;
    bool m_voiceLocked{false};
    bool m_cameraOpen{false};
    bool m_firstUseDone{false};
    QTimer *m_levelPoll{nullptr};
    double m_lastLevel{0};
    ScanState m_scanState;
    TripWindow m_trip;
    QVector<DayOffset> m_days;
    QVector<OccasionWindow> m_occasions;
    QVector<ScanProposal> m_proposals;
    QVector<LibraryItem> m_offered;
    ShortlistResult m_shortlist;
    QVector<Confirmation> m_confirmations;
    void writeAnchorFromNow();
    QVector<NeighbourBound> neighboursFromState() const;
    QVector<GpsPhoto> gpsFromState() const;
};
