pragma ComponentBehavior: Bound
import QtQuick
import QtMultimedia
import TripPlanner.Skin

// Viewfinder over Today and the capture overlay. VideoOutput is paint only.
Item {
    id: cameraView
    objectName: "cameraView"

    Rectangle {
        anchors.fill: parent
        color: Skin.ink
    }

    VideoOutput {
        id: viewfinder
        anchors.fill: parent
        fillMode: VideoOutput.PreserveAspectCrop
        Component.onCompleted: Capture.setVideoOutput(viewfinder)
        Component.onDestruction: Capture.setVideoOutput(null)
    }

    Text {
        id: close
        objectName: "cameraClose"
        anchors.left: parent.left
        anchors.leftMargin: Theme.pageInset
        y: 8
        text: "Close"
        color: Skin.kraft
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        font.weight: Font.DemiBold
        MouseArea {
            anchors.fill: parent
            anchors.margins: -8
            onClicked: Capture.closeCamera()
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: Theme.pageInset
        y: 8
        spacing: 16
        Text {
            text: "Smooth"
            color: Capture.quality === "smooth" ? Skin.cameraChoiceOn : Skin.cameraChoiceOff
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            font.weight: Font.DemiBold
            MouseArea {
                anchors.fill: parent
                anchors.margins: -8
                onClicked: Capture.quality = "smooth"
            }
        }
        Text {
            text: "Standard"
            color: Capture.quality === "standard" ? Skin.cameraChoiceOn : Skin.cameraChoiceOff
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            font.weight: Font.DemiBold
            MouseArea {
                anchors.fill: parent
                anchors.margins: -8
                onClicked: Capture.quality = "standard"
            }
        }
    }

    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: shutter.top
        anchors.bottomMargin: 16
        spacing: 20
        Text {
            text: "Photo"
            color: Capture.mode === "photo" ? Skin.cameraChoiceOn : Skin.cameraChoiceOff
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            font.weight: Font.DemiBold
            MouseArea {
                anchors.fill: parent
                anchors.margins: -8
                onClicked: Capture.mode = "photo"
            }
        }
        Text {
            text: "Video"
            color: Capture.mode === "video" ? Skin.cameraChoiceOn : Skin.cameraChoiceOff
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            font.weight: Font.DemiBold
            MouseArea {
                anchors.fill: parent
                anchors.margins: -8
                onClicked: Capture.mode = "video"
            }
        }
    }

    Rectangle {
        id: shutter
        objectName: "cameraShutter"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 28
        width: 64
        height: 64
        radius: 32
        color: Skin.kraft
        border.color: Skin.navy
        border.width: 2
        MouseArea {
            property bool held: false
            anchors.fill: parent
            onPressed: held = false
            onClicked: {
                if (held)
                    return
                if (Capture.mode === "video") {
                    if (Capture.state === "recording")
                        Capture.stopVideo()
                    else
                        Capture.startVideo()
                } else {
                    Capture.takePhoto()
                }
            }
            onPressAndHold: {
                held = true
                Capture.startVideo()
            }
            onReleased: {
                if (held)
                    Capture.stopVideo()
            }
        }
    }
}
