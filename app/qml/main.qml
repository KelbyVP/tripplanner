import QtQuick
import QtQuick.Controls
import QtQuick.Window
import TripPlanner.Skin

ApplicationWindow {
    id: root

    property string initialPage: "today"
    property bool appReady: false

    width: Platform.ownsWholeScreen ? 480 : 1120
    height: Platform.ownsWholeScreen ? 900 : 820
    minimumWidth: 360
    minimumHeight: 600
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
