#pragma once

#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QString>

// Inlines `Join-Path $PSScriptRoot "..."` dot-sources so a split script
// still reads as one buffer, in source order.
inline QByteArray expandJoinedScripts(const QString &path, int depth = 0)
{
    if (depth > 8)
        return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray raw = file.readAll();
    const QString dir = QFileInfo(path).absolutePath();
    QByteArray out;
    int start = 0;
    const QRegularExpression re(QStringLiteral(
        "^\\.\\s+\\(Join-Path\\s+\\$PSScriptRoot\\s+\"([^\"]+)\"\\)\\s*$"));
    while (start <= raw.size()) {
        int nl = raw.indexOf('\n', start);
        const bool last = nl < 0;
        if (last)
            nl = raw.size();
        QByteArray line = raw.mid(start, nl - start);
        if (line.endsWith('\r'))
            line.chop(1);
        const auto match = re.match(QString::fromUtf8(line));
        if (match.hasMatch()) {
            out += line;
            out += '\n';
            const QString child = dir + QLatin1Char('/')
                + match.captured(1).replace(QLatin1Char('\\'), QLatin1Char('/'));
            QByteArray nested = expandJoinedScripts(child, depth + 1);
            if (nested.endsWith('\n'))
                nested.chop(1);
            if (nested.endsWith('\r'))
                nested.chop(1);
            out += nested;
            if (!out.endsWith('\n'))
                out += '\n';
        } else if (!line.isEmpty() || !last) {
            out += raw.mid(start, (last ? raw.size() : nl + 1) - start);
        }
        if (last)
            break;
        start = nl + 1;
    }
    return out;
}
