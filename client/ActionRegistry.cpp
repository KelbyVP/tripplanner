#include "ActionRegistry.h"

#include "ActionCatalogue.h"
#include "platform/ICapabilities.h"
#include "platform/PlatformCapabilities.h"

namespace {

QVariantMap mapOf(const ActionRow &row, bool enabled)
{
    return QVariantMap{
        {QStringLiteral("id"), row.id},
        {QStringLiteral("label"), row.label},
        {QStringLiteral("sequence"), row.defaultSequence},
        {QStringLiteral("scopeClass"), row.scopeClass},
        {QStringLiteral("destination"), row.destination},
        {QStringLiteral("enabled"), enabled},
    };
}

} // namespace

ActionRegistry::ActionRegistry(ICapabilities *capabilities, QObject *parent)
    : QObject(parent)
    , m_capabilities(capabilities)
{
    if (m_capabilities) {
        connect(m_capabilities, &ICapabilities::capabilitiesChanged,
                this, &ActionRegistry::actionsChanged);
    }
}

ActionRegistry *ActionRegistry::instance()
{
    static ActionRegistry *const registry =
        new ActionRegistry(PlatformCapabilities::instance(), nullptr);
    return registry;
}

ActionRegistry *ActionRegistry::create(QQmlEngine *, QJSEngine *)
{
    ActionRegistry *registry = instance();
    QQmlEngine::setObjectOwnership(registry, QQmlEngine::CppOwnership);
    return registry;
}

bool ActionRegistry::hasKeyboard() const
{
    // No capability set is not a keyboard. Failing closed here is the same
    // rule as the table's: an unasked question never enables a chord.
    return m_capabilities && m_capabilities->hasKeyboard();
}

QVariantList ActionRegistry::actions() const
{
    const bool keyboard = hasKeyboard();
    QVariantList rows;
    rows.reserve(ActionCatalogue::all().size());
    for (const ActionRow &row : ActionCatalogue::all())
        rows.append(mapOf(row, ActionCatalogue::isEnabled(row, keyboard)));
    return rows;
}

QVariantList ActionRegistry::enabledActions() const
{
    const bool keyboard = hasKeyboard();
    QVariantList rows;
    for (const ActionRow &row : ActionCatalogue::all()) {
        if (ActionCatalogue::isEnabled(row, keyboard))
            rows.append(mapOf(row, true));
    }
    return rows;
}

bool ActionRegistry::trigger(const QString &id)
{
    const ActionRow row = ActionCatalogue::byId(id);
    if (row.id.isEmpty())
        return false;
    if (!ActionCatalogue::isEnabled(row, hasKeyboard()))
        return false;
    emit activated(row.id);
    return true;
}

QString ActionRegistry::destinationFor(const QString &id) const
{
    return ActionCatalogue::byId(id).destination;
}
