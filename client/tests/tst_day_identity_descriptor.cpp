// Day-identity descriptor is a named read-only value. No HTTP.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "DayIdentityDescriptor.h"

class TstDayIdentityDescriptor : public QObject
{
    Q_OBJECT

private slots:
    void descriptorNameIsDayIdentityAndReadOnly();
};

void TstDayIdentityDescriptor::descriptorNameIsDayIdentityAndReadOnly()
{
    QCOMPARE(QString(kDayIdentityDescriptor.name), QStringLiteral("day-identity"));
    QCOMPARE(kDayIdentityDescriptor.readOnly, true);
}

QTEST_MAIN(TstDayIdentityDescriptor)
#include "tst_day_identity_descriptor.moc"
