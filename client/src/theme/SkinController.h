#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QColor>

#include "SkinCatalogue.h"

// Device-local current skin. Ctrl+T cycles. No automatic proposals (K14).
class SkinController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString skinId READ skinId NOTIFY skinChanged)
    Q_PROPERTY(QString skinName READ skinName NOTIFY skinChanged)
    Q_PROPERTY(QColor ground READ ground NOTIFY skinChanged)
    Q_PROPERTY(QColor groundCard READ groundCard NOTIFY skinChanged)
    Q_PROPERTY(QColor groundRule READ groundRule NOTIFY skinChanged)
    Q_PROPERTY(QColor textPrimary READ textPrimary NOTIFY skinChanged)
    Q_PROPERTY(QColor textSecondary READ textSecondary NOTIFY skinChanged)
    Q_PROPERTY(QColor accent READ accent NOTIFY skinChanged)
    Q_PROPERTY(QColor bridgeGround READ bridgeGround NOTIFY skinChanged)
    Q_PROPERTY(QColor bridgeText READ bridgeText NOTIFY skinChanged)
    Q_PROPERTY(QColor bridgeAccent READ bridgeAccent NOTIFY skinChanged)
    Q_PROPERTY(QColor warn READ warn NOTIFY skinChanged)
    Q_PROPERTY(QColor alert READ alert NOTIFY skinChanged)
    Q_PROPERTY(QColor ok READ ok NOTIFY skinChanged)
    Q_PROPERTY(QColor info READ info NOTIFY skinChanged)
    Q_PROPERTY(QColor scopeAccent READ scopeAccent NOTIFY skinChanged)
    Q_PROPERTY(bool ornament READ ornament NOTIFY skinChanged)
    Q_PROPERTY(bool useSerif READ useSerif NOTIFY skinChanged)
    Q_PROPERTY(int bodySize READ bodySize NOTIFY skinChanged)
    Q_PROPERTY(int bodyWeight READ bodyWeight NOTIFY skinChanged)
    Q_PROPERTY(int targetMin READ targetMin NOTIFY skinChanged)
    Q_PROPERTY(qreal radiusCard READ radiusCard NOTIFY skinChanged)
    Q_PROPERTY(qreal hairline READ hairline NOTIFY skinChanged)
    Q_PROPERTY(QString fontSerif READ fontSerif CONSTANT)
    Q_PROPERTY(QString fontSans READ fontSans CONSTANT)
    Q_PROPERTY(QVariantList swatches READ swatches CONSTANT)

public:
    explicit SkinController(QObject *parent = nullptr);

    QString skinId() const { return m_tokens.id; }
    QString skinName() const { return m_tokens.name; }
    QColor ground() const { return QColor(m_tokens.ground); }
    QColor groundCard() const { return QColor(m_tokens.groundCard); }
    QColor groundRule() const { return QColor(m_tokens.groundRule); }
    QColor textPrimary() const { return QColor(m_tokens.textPrimary); }
    QColor textSecondary() const { return QColor(m_tokens.textSecondary); }
    QColor accent() const { return QColor(m_tokens.accent); }
    QColor bridgeGround() const { return QColor(m_tokens.bridgeGround); }
    QColor bridgeText() const { return QColor(m_tokens.bridgeText); }
    QColor bridgeAccent() const { return QColor(m_tokens.bridgeAccent); }
    QColor warn() const { return QColor(m_tokens.warn); }
    QColor alert() const { return QColor(m_tokens.alert); }
    QColor ok() const { return QColor(m_tokens.ok); }
    QColor info() const { return QColor(m_tokens.info); }
    QColor scopeAccent() const { return QColor(QStringLiteral("#1F5C8B")); }
    bool ornament() const { return m_tokens.ornament; }
    bool useSerif() const { return m_tokens.useSerif; }
    int bodySize() const { return m_tokens.bodySize; }
    int bodyWeight() const { return m_tokens.bodyWeight; }
    int targetMin() const { return m_tokens.targetMin; }
    qreal radiusCard() const { return 16; }
    qreal hairline() const { return 1; }
    QString fontSerif() const { return QStringLiteral("Source Serif 4"); }
    QString fontSans() const { return QStringLiteral("Segoe UI"); }
    QVariantList swatches() const;

    Q_INVOKABLE QString titleFont() const;
    Q_INVOKABLE void setSkin(const QString &id);
    Q_INVOKABLE void cycle();

signals:
    void skinChanged();

private:
    void apply(const SkinTokens &tokens);
    void persist() const;
    void restore();

    SkinTokens m_tokens;
};
