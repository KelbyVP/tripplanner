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
    title: "Are We There Yet"
    color: Skin.kraft
    visibility: Platform.ownsWholeScreen ? Window.Maximized : Window.Windowed

    // The shortcut set lives on AppFrame, built from the action table
    // (TDD 01 6.4.5). This window owns no chord of its own.
    AppFrame {
        anchors.fill: parent
        initialPage: root.initialPage
    }
}
