import QtQuick
import QtQuick.Controls
import QtQuick.Window
import TripPlanner.Skin

// ApplicationWindow, not Window: Popup and Button need the window overlay for
// correct modal parenting.
ApplicationWindow {
    id: root

    // main.cpp sets this through setInitialProperties.
    property string initialPage: "today"

    // The desktop preview stands in for the phone the design targets, so the
    // window is tall enough to show the whole journal page without a scroll.
    width: 480
    height: 900
    visible: true
    title: "TripPlanner"
    color: Skin.kraft
    visibility: Theme.phoneChrome ? Window.Maximized : Window.Windowed

    AppFrame {
        anchors.fill: parent
        initialPage: root.initialPage
    }

    Shortcut {
        sequence: "Ctrl+T"
        onActivated: Skin.cycle()
    }
}
