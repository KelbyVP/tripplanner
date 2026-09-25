#pragma once

#include <QString>
#include <QStringList>
#include <QtGlobal>

/// Captures Qt message output so pins can assert the capture log markers
/// (seam spec §2.6: capture take refused / capture take lost / capture commit
/// failed / capture exif splice failed; committing raw). Install per test
/// case; the previous handler is restored on scope exit. While installed the
/// messages are swallowed, so keep the scope tight around the actions.
class CaptureLogSpy
{
public:
    CaptureLogSpy() { m_previous = qInstallMessageHandler(&CaptureLogSpy::handle); s_lines.clear(); }
    ~CaptureLogSpy() { qInstallMessageHandler(m_previous); }

    bool saw(const char *marker) const
    {
        for (const QString &line : s_lines) {
            if (line.contains(QLatin1String(marker)))
                return true;
        }
        return false;
    }

private:
    static void handle(QtMsgType, const QMessageLogContext &, const QString &message)
    {
        s_lines.append(message);
    }

    inline static QStringList s_lines;
    QtMessageHandler m_previous{nullptr};
};
