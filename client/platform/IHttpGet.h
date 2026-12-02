#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <functional>

class QFile;

// The read half of an update check. The client names the call. Host supplies
// the Qt Network implementation. No socket lives in this header.
class IHttpGet
{
public:
    virtual ~IHttpGet() = default;

    using Done = std::function<void(const QByteArray &body, const QString &error)>;
    using Progress = std::function<void(qint64 received, qint64 total)>;

    virtual void get(const QUrl &url, const Done &done) = 0;
    virtual void download(const QUrl &url, QFile *file, const Progress &progress,
                          const Done &done) = 0;
};
