#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVector>

#include "TripData.h"

class FixtureTrip;

/// Typed occasion list owned by Today. QML and the detail getters share it.
class OccasionModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        TimeRole = Qt::UserRole + 1,
        ClockRole,
        MeridiemRole,
        NameRole,
        NoteRole,
        EyebrowRole,
        DetailRole,
        CriticalRole,
        TimeColorRole,
        NameColorRole,
        MeridiemColorRole
    };

    explicit OccasionModel(QObject *parent = nullptr);

    void setRows(const QVector<Occasion> &rows);
    void refreshColors();
    const Occasion *at(int row) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

private:
    QVector<Occasion> m_rows;
};

/// What the Today screen shows. C++ properties only - no Qt UI types (K7).
class TodayViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Today)
    QML_SINGLETON

    Q_PROPERTY(QString dateLabel READ dateLabel NOTIFY dateLabelChanged)
    Q_PROPERTY(QString fixtureBanner READ fixtureBanner NOTIFY fixtureChanged)
    Q_PROPERTY(QString journalLine READ journalLine NOTIFY journalChanged)
    Q_PROPERTY(QString stampPlace READ stampPlace NOTIFY journalChanged)
    Q_PROPERTY(QString stampRegion READ stampRegion NOTIFY journalChanged)
    Q_PROPERTY(QString stampDate READ stampDate NOTIFY journalChanged)
    Q_PROPERTY(QString postcardCaption READ postcardCaption NOTIFY journalChanged)
    Q_PROPERTY(QString heroSource READ heroSource NOTIFY journalChanged)
    Q_PROPERTY(QString ashoreRange READ ashoreRange NOTIFY journalChanged)
    Q_PROPERTY(QAbstractItemModel *occasions READ occasions NOTIFY occasionsChanged)
    Q_PROPERTY(int selectedOccasion READ selectedOccasion WRITE setSelectedOccasion
                   NOTIFY selectedOccasionChanged)
    Q_PROPERTY(QString detailTime READ detailTime NOTIFY detailChanged)
    Q_PROPERTY(QString detailName READ detailName NOTIFY detailChanged)
    Q_PROPERTY(QString detailBody READ detailBody NOTIFY detailChanged)
    Q_PROPERTY(QString closeLabel READ closeLabel CONSTANT)
    Q_PROPERTY(QString toastVoiceStart READ toastVoiceStart CONSTANT)
    Q_PROPERTY(QString toastVoiceSaved READ toastVoiceSaved CONSTANT)
    Q_PROPERTY(QString toastPhoto READ toastPhoto CONSTANT)
    Q_PROPERTY(QString toastVideo READ toastVideo CONSTANT)

public:
    // No default argument on purpose: Qt picks the default constructor over
    // create() when one exists, and this singleton must be built by create().
    explicit TodayViewModel(QObject *parent);

    /// Builds the QML singleton and wires it to the fixture singleton.
    static TodayViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    void setFixture(FixtureTrip *fixture);

    QString dateLabel() const;
    QString fixtureBanner() const;
    QString journalLine() const;
    QString stampPlace() const;
    QString stampRegion() const;
    QString stampDate() const;
    QString postcardCaption() const;
    QString heroSource() const;
    QString ashoreRange() const;

    QAbstractItemModel *occasions() const;
    int selectedOccasion() const { return m_selectedOccasion; }
    void setSelectedOccasion(int index);
    QString detailTime() const;
    QString detailName() const;
    QString detailBody() const;
    QString closeLabel() const;
    QString toastVoiceStart() const;
    QString toastVoiceSaved() const;
    QString toastPhoto() const;
    QString toastVideo() const;

signals:
    void dateLabelChanged();
    void fixtureChanged();
    void journalChanged();
    void occasionsChanged();
    void selectedOccasionChanged();
    void detailChanged();

private:
    void notifyAll();

    FixtureTrip *m_fixture{nullptr};
    OccasionModel m_occasions;
    int m_selectedOccasion{-1};
};
