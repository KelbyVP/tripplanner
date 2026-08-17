#pragma once

#include <QAbstractListModel>
#include <QColor>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVector>

#include "TripData.h"

class AssetChannel;
class ITripRepository;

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
    Q_PROPERTY(QString syncChip READ syncChip NOTIFY syncChipChanged)
    Q_PROPERTY(QString journalLine READ journalLine NOTIFY journalChanged)
    Q_PROPERTY(QString stampPlace READ stampPlace NOTIFY journalChanged)
    Q_PROPERTY(QString stampRegion READ stampRegion NOTIFY journalChanged)
    Q_PROPERTY(QString stampDate READ stampDate NOTIFY journalChanged)
    Q_PROPERTY(QString postcardCaption READ postcardCaption NOTIFY journalChanged)
    Q_PROPERTY(QString heroSource READ heroSource NOTIFY journalChanged)
    Q_PROPERTY(QString artworkState READ artworkState NOTIFY artworkStateChanged)
    Q_PROPERTY(QString ashoreRange READ ashoreRange NOTIFY journalChanged)
    Q_PROPERTY(bool hasAshoreRange READ hasAshoreRange NOTIFY journalChanged)
    Q_PROPERTY(QAbstractItemModel *occasions READ occasions NOTIFY occasionsChanged)
    Q_PROPERTY(int selectedOccasion READ selectedOccasion WRITE setSelectedOccasion
                   NOTIFY selectedOccasionChanged)
    Q_PROPERTY(QString detailTime READ detailTime NOTIFY detailChanged)
    Q_PROPERTY(QString detailName READ detailName NOTIFY detailChanged)
    Q_PROPERTY(QString detailBody READ detailBody NOTIFY detailChanged)
    Q_PROPERTY(QString detailHeroSource READ detailHeroSource NOTIFY detailChanged)
    Q_PROPERTY(QString closeLabel READ closeLabel CONSTANT)
    Q_PROPERTY(QString toastVoiceStart READ toastVoiceStart CONSTANT)
    Q_PROPERTY(QString toastVoiceSaved READ toastVoiceSaved CONSTANT)
    Q_PROPERTY(QString toastPhoto READ toastPhoto CONSTANT)
    Q_PROPERTY(QString toastVideo READ toastVideo CONSTANT)
    Q_PROPERTY(bool canGoPrev READ canGoPrev NOTIFY journalChanged)
    Q_PROPERTY(bool canGoNext READ canGoNext NOTIFY journalChanged)
    Q_PROPERTY(bool isLiveDay READ isLiveDay NOTIFY journalChanged)

public:
    // No default argument on purpose: Qt picks the default constructor over
    // create() when one exists, and this singleton must be built by create().
    explicit TodayViewModel(QObject *parent);

    /// Builds the QML singleton and wires the injected trip repository.
    static TodayViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    /// Composition root injects non-owning pointers before the first QML load.
    static void setSharedChannels(AssetChannel *artwork, AssetChannel *caption);
    /// Composition root injects the trip repository before the first QML load.
    static void setSharedTripRepository(ITripRepository *repo);

    void setTripRepository(ITripRepository *repo);

    /// Non-owning. Tests pass FakeArtworkTransport + AssetChannel.
    void setArtworkChannel(AssetChannel *channel);
    /// Non-owning. Tests pass FakeArtworkTransport + AssetChannel.
    void setCaptionChannel(AssetChannel *channel);
    /// Test seam or TP_URL override. Empty leaves the channel idle.
    void setBaseUrl(const QString &url);

    /// Test seam: inject a local cache file URL. Empty clears the override.
    void setCacheFileUrl(const QString &url);
    QString artworkState() const;
    void setArtworkState(const QString &state);

    QString dateLabel() const;
    QString fixtureBanner() const;
    QString syncChip() const;
    QString journalLine() const;
    QString stampPlace() const;
    QString stampRegion() const;
    QString stampDate() const;
    QString postcardCaption() const;
    QString heroSource() const;
    QString ashoreRange() const;
    bool hasAshoreRange() const;

    QAbstractItemModel *occasions() const;
    int selectedOccasion() const { return m_selectedOccasion; }
    void setSelectedOccasion(int index);
    QString detailTime() const;
    QString detailName() const;
    QString detailBody() const;
    QString detailHeroSource() const;
    QString closeLabel() const;
    QString toastVoiceStart() const;
    QString toastVoiceSaved() const;
    QString toastPhoto() const;
    QString toastVideo() const;

    Q_INVOKABLE void selectPrevDay();
    Q_INVOKABLE void selectNextDay();
    Q_INVOKABLE void selectLiveDay();
    bool selectDate(const QDate &date);
    bool canGoPrev() const;
    bool canGoNext() const;
    bool isLiveDay() const;

signals:
    void dateLabelChanged();
    void fixtureChanged();
    void syncChipChanged();
    void journalChanged();
    void occasionsChanged();
    void selectedOccasionChanged();
    void detailChanged();
    void artworkStateChanged();

private:
    void notifyAll();
    void maybeEnsurePostcard();
    void maybeEnsureCaption();
    void maybeEnsureSelectedOccasion();
    /// Walks every other day once. The caller must hold a channel and a
    /// repository; maybeEnsurePostcard() is the one caller and it gates on both.
    void prefetchOtherDays();
    void rememberVisibleHero();
    void logTodayHero();
    QString effectiveBaseUrl() const;

    ITripRepository *m_repo{nullptr};
    AssetChannel *m_channel{nullptr};
    AssetChannel *m_captions{nullptr};
    OccasionModel m_occasions;
    int m_selectedOccasion{-1};
    QString m_cacheFileUrl;
    QString m_visibleHeroUrl;
    QString m_visibleHeroPort;
    QString m_baseUrl;
    QString m_artworkState{QStringLiteral("idle")};
    bool m_prefetchedAll{false};
};
