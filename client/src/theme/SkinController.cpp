#include "SkinController.h"

#include <QQmlEngine>
#include <QSettings>

namespace {

// Set once at start-up, before the QML engine builds the singleton.
bool g_lookLock = false;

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

SkinController *SkinController::create(QQmlEngine *, QJSEngine *)
{
    SkinController *skin = instance();
    QQmlEngine::setObjectOwnership(skin, QQmlEngine::CppOwnership);
    return skin;
}

void SkinController::setLookLock(bool lookLock)
{
    g_lookLock = lookLock;
}

bool SkinController::lookLock()
{
    return g_lookLock;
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

QColor SkinController::tabInk(bool selected, bool dark) const
{
    if (selected)
        return dark ? m_tokens.frame : m_tokens.penRed;
    return dark ? m_tokens.card : m_tokens.navy;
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
    QSettings settings;
    settings.setValue(QLatin1String(kSkinIdKey), m_tokens.id);
}

void SkinController::restore()
{
    if (g_lookLock) {
        // Look-lock path: the capture must paint programme every time, so
        // the stored choice is deliberately ignored here.
        m_tokens = SkinCatalogue::byId(QStringLiteral("programme"));
        return;
    }
    // byId falls back to the first skin, so an id from an older build cannot
    // leave the screen without tokens.
    QSettings settings;
    m_tokens = SkinCatalogue::byId(settings.value(QLatin1String(kSkinIdKey)).toString());
}
