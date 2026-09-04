#include "LayoutService.h"

#include <cmath>

LayoutService::LayoutService(QObject *parent)
    : QObject(parent)
{
}

LayoutService *LayoutService::instance()
{
    static LayoutService *const layout = new LayoutService(nullptr);
    return layout;
}

LayoutService *LayoutService::create(QQmlEngine *, QJSEngine *)
{
    LayoutService *layout = instance();
    QQmlEngine::setObjectOwnership(layout, QQmlEngine::CppOwnership);
    return layout;
}

void LayoutService::setViewport(qreal widthDp, qreal heightDp)
{
    // The shell calls this on every frame of a window drag, because a window
    // emits its width and its height separately. An identical call must not
    // rebind every screen.
    if (qFuzzyCompare(m_widthDp, widthDp) && qFuzzyCompare(m_heightDp, heightDp))
        return;
    m_widthDp = widthDp;
    m_heightDp = heightDp;
    m_profile = LayoutCatalogue::forWidth(widthDp);
    emit viewportChanged();
}

QString LayoutService::sizeClassFor(qreal widthDp) const
{
    return LayoutCatalogue::forWidth(widthDp).sizeClass;
}

qreal LayoutService::dp(qreal units) const
{
    return units * m_density;
}

qreal LayoutService::sp(qreal units) const
{
    return dp(units) * m_textScale;
}

bool LayoutService::compact() const
{
    return m_profile.sizeClass == QLatin1String("compact");
}

bool LayoutService::medium() const
{
    return m_profile.sizeClass == QLatin1String("medium");
}

bool LayoutService::expanded() const
{
    return m_profile.sizeClass == QLatin1String("expanded");
}

void LayoutService::setTextScale(qreal scale)
{
    const qreal clamped = LayoutCatalogue::clampTextScale(scale);
    if (qFuzzyCompare(m_textScale, clamped))
        return;
    m_textScale = clamped;
    emit textScaleChanged();
}

void LayoutService::setDensity(qreal density)
{
    // NaN compares false against everything, so `<= 0` alone lets it through
    // and every dp() and sp() answers NaN from then on - a screen of unset
    // sizes, with nothing to trace it back to. LayoutCatalogue::forWidth and
    // clampTextScale both name NaN; this is the third input, and it is
    // QML-writable, so it names it too.
    if (std::isnan(density) || density <= 0)
        return;
    if (qFuzzyCompare(m_density, density))
        return;
    m_density = density;
    emit metricsChanged();
}
