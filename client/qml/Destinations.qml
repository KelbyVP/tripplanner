pragma Singleton
import QtQuick

QtObject {
    readonly property var tabs: [
        { id: "today", label: "Today", stubLine: "", page: "today" },
        { id: "ports", label: "Ports",
          stubLine: "Port days arrive in a later slice.", page: "stub" },
        { id: "pack", label: "Pack",
          stubLine: "Packing list arrives in Brief 07.", page: "stub" },
        { id: "memories", label: "Memories",
          stubLine: "Captures arrive in a later slice.", page: "stub" }
    ]

    /// The table row for a destination id. An unknown id reads as Today.
    function tabOf(id) {
        for (var i = 0; i < tabs.length; ++i) {
            if (tabs[i].id === id)
                return tabs[i]
        }
        return tabs[0]
    }

    /// True when id is a tab, so --page leaveby is not treated as one.
    function has(id) {
        return tabOf(id).id === id
    }

    /// The bar position of a destination id. An unknown id reads as Today.
    function indexOf(id) {
        return tabs.indexOf(tabOf(id))
    }
}
