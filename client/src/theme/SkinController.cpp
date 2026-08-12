#include "SkinController.h"

#include <QSettings>

SkinController::SkinController(QObject *parent)
    : QObject(parent)
{
    restore();
}

QVariantList SkinController::swatches() const
{
    QVariantList list;
    for (const auto &s : SkinCatalogue::all())
        list.push_back(SkinCatalogue::toVariantMap(s));
    return list;
}

QString SkinController::titleFont() const
{
    return m_tokens.useSerif ? fontSerif() : fontSans();
}

void SkinController::setSkin(const QString &id)
{
    apply(SkinCatalogue::byId(id));
}

void SkinController::cycle()
{
    const auto ids = SkinCatalogue::ids();
    const int idx = ids.indexOf(m_tokens.id);
    const int next = (idx + 1) % ids.size();
    apply(SkinCatalogue::byId(ids.at(next)));
}

void SkinController::apply(const SkinTokens &tokens)
{
    m_tokens = tokens;
    persist();
    emit skinChanged();
}

void SkinController::persist() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("skin/id"), m_tokens.id);
}

void SkinController::restore()
{
    QSettings settings;
    Q_UNUSED(settings);
    // Jill look-lock: always start on Programme/Jill cream
    m_tokens = SkinCatalogue::byId(QStringLiteral("programme"));
}
