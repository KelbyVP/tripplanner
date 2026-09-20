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
    property bool appReady: false

    // The desktop preview stands in for the phone the design targets, so the
    // window is tall enough to show the whole journal page without a scroll.
    width: 480
    height: 900
    visible: true
    title: "Are We There Yet"
    color: Skin.kraft
    visibility: Platform.ownsWholeScreen ? Window.Maximized : Window.Windowed

    SplashFrame {
        id: splash
        anchors.fill: parent
        visible: !root.appReady
    }

    Loader {
        id: appLoader
        anchors.fill: parent
        active: root.appReady
        sourceComponent: AppFrame {
            initialPage: root.initialPage
        }
    }

    Timer {
        id: readyTimer
        interval: 20
        running: true
        repeat: false
        onTriggered: {
            root.appReady = true
        }
    }
}
