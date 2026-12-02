#pragma once

#include <QString>
#include <QVariantList>

class InTownViewModel;

// Shortlist plate for In Town. The view model forwards the QML calls here.
class InTownShortlistVM
{
public:
    explicit InTownShortlistVM(InTownViewModel &owner);

    QString placeHeading() const;
    QString heroLine() const;
    QVariantList cards() const;

    void openPlace(const QString &placeName, const QString &country,
                   int deadlineMin, int earliestStartMin);
    void tapCard(const QString &optionId);
    void cantCard(const QString &optionId);
    void skipCard(const QString &optionId);
    int rankFor(const QString &optionId) const;
    QString markFor(const QString &optionId) const;

private:
    InTownViewModel &m_owner;
};
