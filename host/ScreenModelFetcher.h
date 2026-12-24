#pragma once

#include "QNetworkHttpGet.h"

#include <QObject>
#include <QString>
#include <QUrl>

/// Ensures `<appData>/models/clip_vision_int8.onnx` is present and matches
/// `expectedSha256`. Downloads to `.part`, verifies SHA-256 fail-closed,
/// renames atomically, and emits `modelReady(path)`.
class ScreenModelFetcher : public QObject
{
    Q_OBJECT

public:
    explicit ScreenModelFetcher(IHttpGet *http = nullptr, QObject *parent = nullptr);

    void setAppDataDir(const QString &dir);
    QString appDataDir() const { return m_appDataDir; }

    void setModelUrl(const QUrl &url);
    QUrl modelUrl() const { return m_modelUrl; }

    void setExpectedSha256(const QString &sha256);
    QString expectedSha256() const { return m_expectedSha256; }

    QString modelPath() const;
    bool inFlight() const { return m_inFlight; }

    void ensureModel();
    void cancel();

signals:
    void downloadProgress(qint64 received, qint64 total);
    void modelReady(const QString &path);
    void modelFailed(const QString &error);

private:
    QNetworkHttpGet m_ownedHttp;
    IHttpGet *m_http{nullptr};
    QString m_appDataDir;
    QUrl m_modelUrl;
    QString m_expectedSha256;
    bool m_inFlight{false};
};
