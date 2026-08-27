import QtQuick
import QtQuick.Controls
import TripPlanner.Skin

// Phone capture row: voice, photo, video. Fixture only - nothing is stored.
Item {
    id: capture
    implicitHeight: 48
    height: implicitHeight

    // One button shape, three icons. `enabled` propagates from this Item, so
    // no button declares it again.
    component CaptureButton: Button {
        id: button
        property alias iconSource: icon.source

        implicitWidth: 48
        implicitHeight: 48
        padding: 4
        display: AbstractButton.IconOnly

        background: Rectangle {
            implicitWidth: 48
            implicitHeight: 48
            radius: 8
            color: button.down ? Skin.rule : Skin.card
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

    Row {
        anchors.centerIn: parent
        spacing: 12

        CaptureButton {
            iconSource: "qrc:/qt/qml/TripPlanner/assets/icons/capture_mic.png"
            onPressed: capture.flash(Today.toastVoiceStart)
            onReleased: capture.flash(Today.toastVoiceSaved)
        }
        CaptureButton {
            iconSource: "qrc:/qt/qml/TripPlanner/assets/icons/capture_camera.png"
            onClicked: capture.flash(Today.toastPhoto)
        }
        CaptureButton {
            iconSource: "qrc:/qt/qml/TripPlanner/assets/icons/capture_video.png"
            onClicked: capture.flash(Today.toastVideo)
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
            font.pixelSize: 12
        }
        Timer {
            id: hideTimer
            interval: 1500
            onTriggered: toast.opacity = 0
        }
    }
}
