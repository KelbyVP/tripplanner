#pragma once

#include <QString>
#include <QStringList>

/// One invite code after trim, or after the redeem normalizer.
class InviteCode
{
public:
    static InviteCode normalize(const QString &raw);
    static InviteCode fromArguments(const QStringList &args);
    static InviteCode fromEnvironment();

    bool isEmpty() const;
    QString text() const;

private:
    explicit InviteCode(QString text);

    QString m_text;
};
