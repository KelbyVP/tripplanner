// Occasion descriptor is a named read-only value. No HTTP.
#include "TpNoModalDialogs.h"

#include <QtTest>

#include "OccasionDescriptor.h"

class TstOccasionDescriptor : public QObject
{
    Q_OBJECT

private slots:
    void descriptorNameIsOccasionsAndReadOnly();
};

void TstOccasionDescriptor::descriptorNameIsOccasionsAndReadOnly()
{
    QCOMPARE(QString(kOccasionDescriptor.name), QStringLiteral("occasions"));
    QCOMPARE(kOccasionDescriptor.readOnly, true);
}

QTEST_MAIN(TstOccasionDescriptor)
#include "tst_occasion_descriptor.moc"
