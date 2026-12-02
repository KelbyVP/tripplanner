#pragma once

#include <QString>
#include <QStringList>

/// argv for one launch. The composition root asks this instead of scanning
/// the list itself.
struct LaunchOptions {
    bool smoke = false;
    bool lookLock = false;
    QString page;

    static LaunchOptions parse(const QStringList &args)
    {
        LaunchOptions options;
        options.smoke = args.contains(QStringLiteral("--smoke"));
        options.lookLock = args.contains(QStringLiteral("--look-lock"));
        const int pageIndex = args.indexOf(QStringLiteral("--page"));
        if (pageIndex >= 0 && pageIndex + 1 < args.size())
            options.page = args.at(pageIndex + 1);
        return options;
    }
};
