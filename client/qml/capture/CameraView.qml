pragma ComponentBehavior: Bound
import QtQuick
import QtMultimedia
import TripPlanner.Skin

// Viewfinder over Today and the capture overlay.
// VideoOutput is paint only. On Android a fullscreen native surface eats every
// touch, so the viewfinder is inset and Close / shutter / mode sit outside it.
Item {
    id: cameraView
    objectName: "cameraView"

    readonly property int topChrome: Theme.sp(48)
    readonly property int bottomChrome: Theme.sp(132)

    Rectangle {
        anchors.fill: parent
        color: Skin.ink
    }

    VideoOutput {
        id: viewfinder
        objectName: "cameraViewfinder"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: cameraView.topChrome
        anchors.bottom: parent.bottom
        anchors.bottomMargin: cameraView.bottomChrome
        fillMode: VideoOutput.PreserveAspectCrop
        // Native surface must not steal chrome taps (Android).
        enabled: false
        Component.onCompleted: Capture.setVideoOutput(viewfinder)
        Component.onDestruction: Capture.setVideoOutput(null)
    }

    Text {
        id: saving
        objectName: "cameraSaving"
        anchors.horizontalCenter: parent.horizontalCenter
        y: 8
        text: "Saving..."
        visible: Capture.state === "saving"
        color: Skin.kraft
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        font.weight: Font.DemiBold
    }

    // Capture's toast sentences were write-only before this label: setToast
    // emitted with no QML consumer, so every terminal outcome on the device
    // looked identical.
    Text {
        id: cameraToast
        objectName: "cameraToast"
        anchors.horizontalCenter: parent.horizontalCenter
        y: saving.visible ? 32 : 8
        text: Capture.toast
        visible: Capture.toast.length > 0
        color: Skin.kraft
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        font.weight: Font.DemiBold
    }

    Item {
        id: topBar
        objectName: "cameraTopChrome"
        z: 10
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: cameraView.topChrome

        Text {
            id: close
            objectName: "cameraClose"
            anchors.left: parent.left
            anchors.leftMargin: Theme.pageInset
            anchors.verticalCenter: parent.verticalCenter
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
            anchors.verticalCenter: parent.verticalCenter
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
    }

    Item {
        id: bottomBar
        objectName: "cameraBottomChrome"
        z: 10
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: cameraView.bottomChrome

        Column {
            anchors.left: parent.left
            anchors.leftMargin: Theme.pageInset
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10
            Text {
                objectName: "cameraFacingRear"
                text: Capture.rearLabel
                color: Capture.facing === "rear" ? Skin.cameraChoiceOn : Skin.cameraChoiceOff
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                font.weight: Font.DemiBold
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -8
                    onClicked: Capture.facing = "rear"
                }
            }
            Text {
                objectName: "cameraFacingFront"
                text: Capture.frontLabel
                color: Capture.facing === "front" ? Skin.cameraChoiceOn : Skin.cameraChoiceOff
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                font.weight: Font.DemiBold
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -8
                    onClicked: Capture.facing = "front"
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
}
