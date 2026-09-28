import QtQuick
import QtQuick.Controls
import TripPlanner.Skin

// Phone capture row: one camera button. It opens the same camera the
// Memories take verbs open, in photo mode (v2 finding 10 / K18). There is no
// second voice gesture here - hold-to-talk lives only on the Memories take
// row.
Item {
    id: capture
    implicitHeight: 48
    height: implicitHeight

    // One button shape. `enabled` propagates from this Item, so no button
    // declares it again.
    component CaptureButton: Button {
        id: button
        property alias iconSource: icon.source
        property bool forceDown: false

        implicitWidth: 48
        implicitHeight: 48
        padding: 4
        display: AbstractButton.IconOnly

        background: Rectangle {
            implicitWidth: 48
            implicitHeight: 48
            radius: 8
            color: (button.down || button.forceDown) ? Skin.captureButtonDown : Skin.captureButton
            border.width: 1
            border.color: Skin.navy
        }
        contentItem: Image {
            id: icon
            anchors.fill: parent
            anchors.margins: 4
            fillMode: Image.PreserveAspectFit
            smooth: true
        }
    }

    function flash(message) {
        toastText.text = message
        toast.opacity = 1
        hideTimer.restart()
    }

    Connections {
        target: Capture
        function onToastChanged() {
            if (Capture.toast.length > 0)
                capture.flash(Capture.toast)
        }
    }

    Row {
        anchors.centerIn: parent
        spacing: 12

        CaptureButton {
            iconSource: "qrc:/qt/qml/TripPlanner/assets/icons/capture_camera.png"
            onClicked: {
                Capture.mode = "photo"
                Capture.openCamera()
            }
        }
    }

    Rectangle {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.top
        anchors.bottomMargin: 8
        width: Math.min(capture.width - 32, toastText.implicitWidth + 28)
        height: 34
        radius: 17
        color: Skin.ink
        opacity: 0
        visible: opacity > 0.01
        Behavior on opacity { NumberAnimation { duration: 160 } }
        Text {
            id: toastText
            anchors.centerIn: parent
            color: Skin.kraft
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
        }
        Timer {
            id: hideTimer
            interval: 1500
            onTriggered: toast.opacity = 0
        }
    }
}
