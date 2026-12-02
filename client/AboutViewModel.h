#pragma once

#include <QString>

// About-sheet copy. The gate still owns whether the sheet is open.
class AboutViewModel
{
public:
    QString title() const;
    QString settingsLabel() const;
    QString versionLine() const;
};
