#pragma once

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

struct WardrobeItem {
    QString id;
    QString name;
    QString category{QStringLiteral("top")};
    QString formality{QStringLiteral("casual")};
    QString warmth{QStringLiteral("mild")};
    QString color;
    double weightKg{0.35};
    QString photoPath;
    bool locked{false};
    bool privateCoupleOnly{false};
    QString privateNotes;

    QJsonObject toJson() const;
    static WardrobeItem fromJson(const QJsonObject &obj);
};

struct WardrobeOutfit {
    QString id;
    QString dayIso;
    QString occasionLabel;
    QStringList itemIds;

    QJsonObject toJson() const;
    static WardrobeOutfit fromJson(const QJsonObject &obj);
};

struct WardrobeTryOnRow {
    QString jobId;
    QString itemId;
    QString itemName;
    QString status;
    QString statusLine;
    bool consentGranted{false};

    QJsonObject toJson() const;
    static WardrobeTryOnRow fromJson(const QJsonObject &obj);
};

class WardrobeService : public QObject
{
    Q_OBJECT

public:
    explicit WardrobeService(QObject *parent = nullptr);
    explicit WardrobeService(const QString &storagePath, QObject *parent = nullptr);

    static QString defaultStoragePath();

    void setStoragePath(const QString &path);
    QString storagePath() const { return m_storagePath; }

    QString upsertItem(const WardrobeItem &item);
    QString addItem(const QString &name,
                    const QString &category,
                    const QString &formality = QStringLiteral("casual"),
                    const QString &warmth = QStringLiteral("mild"),
                    const QString &color = {},
                    double weightKg = 0.35,
                    const QString &photoPath = {},
                    bool locked = false,
                    bool privateCoupleOnly = false,
                    const QString &privateNotes = {});
    bool removeItem(const QString &id);

    bool setItemLocked(const QString &id, bool locked);
    bool isItemLocked(const QString &id) const;

    int importFolder(const QString &dirPath);

    bool assignOutfit(const QString &dayIso,
                      const QString &occasionLabel,
                      const QStringList &itemIds);
    QStringList recommendOutfit(const QString &dayIso,
                                const QString &occasionLabel,
                                const QString &targetFormality = QStringLiteral("smart"),
                                const QString &targetWarmth = QStringLiteral("mild")) const;
    QVector<WardrobeOutfit> outfits() const { return m_outfits; }
    WardrobeOutfit outfitFor(const QString &dayIso, const QString &occasionLabel) const;

    bool recordRejectReason(const QString &itemId, const QString &reason);
    double itemPreferenceWeight(const QString &itemId) const;
    double warmthBias() const { return m_warmthBias; }
    double formalityBias() const { return m_formalityBias; }
    int rejectReasonCount(const QString &reason) const;

    QString quotaSummaryLine() const;
    double quotaFeasibilityRatio() const;

    bool requestTryOn(const QString &itemId, bool consentGranted);
    QString tryOnRefusalLine() const { return m_tryOnRefusalLine; }
    QVector<WardrobeTryOnRow> tryOnRows() const { return m_tryOnRows; }

    bool coupleScopeEnabled() const { return m_coupleScopeEnabled; }
    void setCoupleScopeEnabled(bool enabled);
    QString addPrivateCoupleItem(const QString &name,
                                 const QString &category,
                                 const QString &necklineOrPrivateNotes,
                                 const QString &photoPath = {});
    bool setPrivateCoupleNotes(const QString &itemId, const QString &notes);

    QVector<WardrobeItem> publicSafeItems() const;
    QVector<WardrobeItem> visibleItems() const;
    QVector<WardrobeItem> privateCoupleItems() const;
    WardrobeItem itemById(const QString &id) const;

signals:
    void wardrobeChanged();

private:
    void loadFromDisk();
    void saveToDisk() const;
    int indexOfItem(const QString &id) const;
    static QString normalizeFormality(const QString &formality);
    static QString normalizeWarmth(const QString &warmth);
    static QString humanizeStem(const QString &stem);

    QString m_storagePath;
    bool m_coupleScopeEnabled{false};
    double m_warmthBias{0.0};
    double m_formalityBias{0.0};
    QHash<QString, double> m_itemScoreDeltas;
    QHash<QString, int> m_rejectCounts;
    QVector<WardrobeItem> m_items;
    QVector<WardrobeOutfit> m_outfits;
    QVector<WardrobeTryOnRow> m_tryOnRows;
    QString m_tryOnRefusalLine;
};
