#pragma once

#include <QString>
#include <QStringList>

/// argv for one launch. The composition root asks this instead of scanning
/// the list itself.
struct LaunchOptions {
    bool smoke = false;
    bool lookLock = false;
    QString page;
    QString demoState;
    bool hasDemoOffset = false;
    int demoOffsetMinutes = 0;

    static LaunchOptions parse(const QStringList &args)
    {
        LaunchOptions options;
        options.smoke = args.contains(QStringLiteral("--smoke"));
        options.lookLock = args.contains(QStringLiteral("--look-lock"));
        const int pageIndex = args.indexOf(QStringLiteral("--page"));
        if (pageIndex >= 0 && pageIndex + 1 < args.size())
            options.page = args.at(pageIndex + 1);
        const int stateIndex = args.indexOf(QStringLiteral("--demo-state"));
        if (stateIndex >= 0 && stateIndex + 1 < args.size()) {
            const QString state = args.at(stateIndex + 1);
            if (state == QStringLiteral("ok") || state == QStringLiteral("warn")
                || state == QStringLiteral("alert"))
                options.demoState = state;
        }
        const int offsetIndex = args.indexOf(QStringLiteral("--demo-offset"));
        if (offsetIndex >= 0 && offsetIndex + 1 < args.size()) {
            bool ok = false;
            const int minutes = args.at(offsetIndex + 1).toInt(&ok);
            if (ok) {
                options.hasDemoOffset = true;
                options.demoOffsetMinutes = minutes;
            }
        }
        return options;
    }
};
