#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>

#include "UpdateService.h"

class UpdateViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Update)
    QML_SINGLETON

    Q_PROPERTY(bool hasUpdate READ hasUpdate NOTIFY updateStateChanged)
    Q_PROPERTY(bool canDownload READ canDownload NOTIFY updateStateChanged)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY updateStateChanged)
    Q_PROPERTY(QString currentVersion READ currentVersion NOTIFY updateStateChanged)
    Q_PROPERTY(QString notes READ notes NOTIFY updateStateChanged)
    Q_PROPERTY(bool isDownloading READ isDownloading NOTIFY downloadingChanged)
    Q_PROPERTY(qreal downloadProgress READ downloadProgress NOTIFY progressChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)

public:
    explicit UpdateViewModel(QObject *parent);
    static UpdateViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    bool hasUpdate() const { return m_hasUpdate; }
    bool canDownload() const;
    QString latestVersion() const { return m_info.version; }
    QString currentVersion() const;
    QString notes() const { return m_info.notes; }
    bool isDownloading() const { return m_isDownloading; }
    qreal downloadProgress() const { return m_progress; }
    QString statusMessage() const { return m_statusMessage; }

    QUrl resolvedDownloadUrl() const;

    Q_INVOKABLE void checkForUpdate();
    Q_INVOKABLE void downloadAndInstall();
    Q_INVOKABLE void cancelDownload();
    Q_INVOKABLE void dismiss();
    Q_INVOKABLE void openDownloadUrl();

signals:
    void updateStateChanged();
    void downloadingChanged();
    void progressChanged();
    void statusChanged();

private:
    UpdateArtifact activeArtifact() const;

    UpdateService *m_service{nullptr};
    UpdateInfo m_info;
    bool m_hasUpdate{false};
    bool m_isDownloading{false};
    bool m_cancelledByUser{false};
    qreal m_progress{0.0};
    QString m_statusMessage;
};
