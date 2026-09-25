#pragma once

#include "capture/CaptureClock.h"
#include "capture/CaptureIndex.h"
#include "capture/CaptureSources.h"
#include "platform/IPlatformServices.h"

#include <QAbstractListModel>
#include <QObject>
#include <QString>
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

/// Recording state machine. Capture QML forwards take/toast onto this.
class CaptureSession : public QObject
{
    Q_OBJECT

public:
    explicit CaptureSession(QObject *parent = nullptr);

    QString toast() const;
    QString state() const;
    QString mode() const;
    void setMode(const QString &mode);
    QString quality() const;
    void setQuality(const QString &quality);
    QString facing() const;
    void setFacing(const QString &facing);
    bool voiceLocked() const;
    bool cameraOpen() const;
    int clipRemainS() const;
    double level() const;

    void startVoice();
    void stopVoice();
    void lockVoice();
    void openCamera();
    void closeCamera();
    void takePhoto();
    void startVideo();
    void stopVideo();
    void setVideoOutput(QObject *output);

    void setDayStamp(const DayStamp &stamp);
    void setSources(MediaSource *media, ClockSource *clock,
                    LocationSource *location, StorageSource *storage);
    void setMedia(MediaSource *media);
    void setLocation(LocationSource *location);
    void setIndex(CaptureIndex *index);
    void setFaceIndex(FaceIndex *index);
    void setSpeech(ISpeechController *speech);
    void indexIdle();
    void setAppStatePath(const QString &path);
    void setMediaRoot(const QString &root);
    void setPlatform(IPlatformServices *platform);
    void setRecent(CaptureRecentModel *recent);
    void notePositionFix();

    CaptureIndex *index() const;
    FaceIndex *faceIndex() const;
    StorageSource *storage() const;
    ClockSource *clock() const;
    IPlatformServices *platform() const;
    QString mediaRoot() const;
    DayStamp dayStamp() const;
    bool firstUseDone() const;
    void persistFirstUse();
    void setToast(const QString &text);
    void setState(const QString &state);
    void refreshRecent();

signals:
    void toastChanged();
    void stateChanged();
    void modeChanged();
    void qualityChanged();
    void facingChanged();
    void clipRemainSChanged();
    void levelChanged();

private:
    bool storageRefused(qint64 bytes);
    bool storageRefusedVideo();
    void warnStorageIfNeeded();
    bool commitTake(const QString &kind, const MediaTake &take);
    void requestTranscript(const QString &id, const QString &path);
    void onSpeechRecognized(const QString &text);
    void onSpeechError(const QString &message);
    QString deviceId() const;
    void onCaptureTick();
    void finishHarvest(const MediaTake &take, bool timedOut = false);
    void writeClockAnchor();

    CaptureRecentModel *m_recent{nullptr};
    CaptureIndex *m_index{nullptr};
    FaceIndex *m_faceIndex{nullptr};
    ISpeechController *m_speech{nullptr};
    QString m_pendingTranscriptId;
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
    QString m_facing{QStringLiteral("rear")};
    bool m_voiceLocked{false};
    bool m_cameraOpen{false};
    int m_clipRemainS{0};
    bool m_clipAutoStopped{false};
    QTimer m_tick;
    double m_emittedLevel{0};
    int m_saveTicks{0};
    bool m_stillRetried{false};
    QString m_saveKind;
    QString m_afterSave;
};
