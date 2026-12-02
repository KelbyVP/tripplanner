#include "SkinController.h"

#include "AppMode.h"
#include "ui/QmlSingleton.h"

#include "StartupClock.h"
#include "SemanticPalette.h"

#include <QQmlEngine>
#include "ISettingsStore.h"

namespace {

// Set once at start-up, before the QML engine builds the singleton.

const char *const kSkinIdKey = "skin/id";

} // namespace

SkinController::SkinController(QObject *parent)
    : QObject(parent)
{
    restore();
}

SkinController *SkinController::instance()
{
    static SkinController *const skin = new SkinController(nullptr);
    return skin;
}

SkinController *SkinController::create(QQmlEngine *engine, QJSEngine *)
{
    StartupClock::instance().mark(QStringLiteral("skin_create"));
    return qmlSingleton<SkinController>(engine, [] { return SkinController::instance(); });
}

void SkinController::markStartup(const QString &name) const
{
    StartupClock::instance().mark(name);
}

void SkinController::releaseStartupPaint()
{
    if (m_startupPaint)
        return;
    m_startupPaint = true;
    emit startupPaintChanged();
}

void SkinController::setLookLock(bool lookLock)
{
    AppMode::setLookLock(lookLock);
}

bool SkinController::lookLock()
{
    return AppMode::lookLock();
}

void SkinController::setSkin(const QString &id)
{
    apply(SkinCatalogue::byId(id));
}

void SkinController::cycle()
{
    const QStringList ids = SkinCatalogue::ids();
    const int index = ids.indexOf(m_tokens.id);
    apply(SkinCatalogue::byId(ids.at((index + 1) % ids.size())));
}

QColor SkinController::marginRule() const
{
    return colorFor(QStringLiteral("marginRule"));
}

QColor SkinController::scrim() const
{
    return colorFor(QStringLiteral("scrim"));
}

QColor SkinController::colorFor(const QString &state) const
{
    return SemanticPalette::colorFor(m_tokens, state);
}

QColor SkinController::frameInk() const
{
    return SemanticPalette::frameInk(m_tokens, false);
}

QColor SkinController::frameInkDark() const
{
    return SemanticPalette::frameInk(m_tokens, true);
}

QColor SkinController::frameGround() const
{
    return SemanticPalette::frameGround(m_tokens, false);
}

QColor SkinController::frameGroundDark() const
{
    return SemanticPalette::frameGround(m_tokens, true);
}

QColor SkinController::frameStatusInk() const
{
    return SemanticPalette::frameStatusInk(m_tokens, false);
}

QColor SkinController::frameStatusInkDark() const
{
    return SemanticPalette::frameStatusInk(m_tokens, true);
}

QColor SkinController::tabInk(bool selected, bool dark) const
{
    // Gap S6: this used to be the fourth place a state became a colour.
    return SemanticPalette::navInk(m_tokens, selected, dark);
}

void SkinController::apply(const SkinTokens &tokens)
{
    if (tokens.id == m_tokens.id)
        return;
    m_tokens = tokens;
    if (!lookLock())
        persist();
    emit skinChanged();
}

void SkinController::persist() const
{
    QSettingsStore settings;
    settings.setValue(QLatin1String(kSkinIdKey), m_tokens.id);
}

void SkinController::restore()
{
    if (AppMode::lookLock()) {
        // Look-lock path: the capture must paint programme every time, so
        // the stored choice is deliberately ignored here.
        m_tokens = SkinCatalogue::byId(QStringLiteral("programme"));
        return;
    }
    // byId falls back to the first skin, so an id from an older build cannot
    // leave the screen without tokens.
    QSettingsStore settings;
    m_tokens = SkinCatalogue::byId(settings.value(QLatin1String(kSkinIdKey)).toString());
}


