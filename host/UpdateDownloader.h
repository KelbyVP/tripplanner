#pragma once

#include "UpdateService.h"
#include "platform/IHttpGet.h"

#include <QString>
#include <functional>

class UpdateDownloader
{
public:
    using Progress = std::function<void(qint64 received, qint64 total)>;
    using Finished = std::function<void(const QString &path, const QString &error)>;

    static bool verifyFileSha256(const QString &filePath, const QString &expectedSha256);

    static void save(IHttpGet &http, const UpdateArtifact &artifact, const QString &targetPath,
                     const Progress &progress, const Finished &finished);
};
