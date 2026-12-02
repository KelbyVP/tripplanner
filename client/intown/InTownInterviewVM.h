#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

class InTownViewModel;

// Interview plate for In Town. The view model forwards the QML calls here.
class InTownInterviewVM
{
public:
    explicit InTownInterviewVM(InTownViewModel &owner);

    bool active() const;
    int questionCount() const;
    int questionNumber() const;
    QString prompt() const;
    QString type() const;
    QVariantList chips() const;
    QStringList optionLabels() const;
    QString progressLine() const;
    int numberValue() const;

    void begin();
    void toggleChip(const QString &label);
    void setChoice(const QString &label);
    void setNumber(int minutes);
    void setText(const QString &text);
    void next();
    void back();
    void finish();

private:
    InTownViewModel &m_owner;
};
