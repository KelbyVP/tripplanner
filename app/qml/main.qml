import QtQuick
import QtQuick.Controls
import QtQuick.Window
import TripPlanner.Skin

ApplicationWindow {
    id: root

    property string initialPage: "today"
    property bool appReady: false

    width: 480
    height: 900
    visible: true
    title: "Are We There Yet"
    color: Skin.kraft
    visibility: Platform.ownsWholeScreen ? Window.Maximized : Window.Windowed

    SplashFrame {
        id: splashFrame
        anchors.fill: parent
        visible: !root.appReady
        z: 10
    }

    Loader {
        id: appFrameLoader
        anchors.fill: parent
        asynchronous: true
        source: "AppFrame.qml"
        onLoaded: {
            item.initialPage = root.initialPage
            root.appReady = true
        }
    }
}
