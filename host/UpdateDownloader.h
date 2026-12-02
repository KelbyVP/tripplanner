#pragma once

#include "platform/IHttpGet.h"
#include "UpdateService.h"

#include <QString>

#include <functional>

class UpdateDownloader
{
public:
    using Progress = std::function<void(qint64 received, qint64 total)>;
    using Finished = std::function<void(const QString &path, const QString &error)>;

    static void save(IHttpGet &http, const UpdateArtifact &artifact, const QString &targetPath,
                     const Progress &progress, const Finished &finished);
};
