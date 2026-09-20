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

    AppFrame {
        id: appFrame
        anchors.fill: parent
        initialPage: root.initialPage
        Component.onCompleted: root.appReady = true
    }
}
