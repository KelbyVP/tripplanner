pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import QtMultimedia
import TripPlanner.Skin

// Viewfinder over Today and the capture overlay.
// VideoOutput is paint only. On Android a fullscreen native surface eats every
// touch, so the viewfinder is inset and Close / shutter / mode sit outside it.
Item {
    id: cameraView
    objectName: "cameraView"

    // Step 3: the last-shot thumbnail opens that picture. This camera lives
    // under its own module and cannot reach Memories, so it asks the shell; the
    // shell closes the viewfinder and opens the matching memory detail.
    signal lastStillActivated()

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

    Rectangle {
        id: shutterFlash
        objectName: "shutterFlash"
        anchors.fill: viewfinder
        color: "white"
        opacity: 0
        z: 2
        NumberAnimation {
            id: flashFade
            target: shutterFlash
            property: "opacity"
            from: 0.92
            to: 0
            duration: 320
        }
    }

    Connections {
        target: Capture
        function onStillSaved() { flashFade.restart() }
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

        // Step 3: Close is a real target, not 14px type. It keeps a finished
        // still and is the same as system back for the viewfinder on top.
        Rectangle {
            id: close
            objectName: "cameraClose"
            anchors.left: parent.left
            anchors.leftMargin: Theme.pageInset
            anchors.verticalCenter: parent.verticalCenter
            width: 72
            height: 40
            radius: 4
            color: Skin.ink
            border.color: Skin.kraft
            border.width: 1
            Text {
                anchors.centerIn: parent
                text: "Close"
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                font.weight: Font.DemiBold
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Capture.closeCamera()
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

        // The standard Android camera-flip control: two arrows chasing each
        // other around a circle (Material cameraswitch), drawn as vectors.
        // No lens word here - Back is already the navigation label.
        Item {
            objectName: "cameraFlip"
            anchors.left: parent.left
            anchors.leftMargin: Theme.pageInset
            anchors.verticalCenter: parent.verticalCenter
            width: 48
            height: 48
            Shape {
                anchors.centerIn: parent
                width: 28
                height: 28
                antialiasing: true
                ShapePath {
                    strokeColor: Skin.kraft
                    strokeWidth: 2
                    fillColor: "transparent"
                    PathMove { x: 5.54; y: 10.92 }
                    PathArc {
                        x: 22.46; y: 10.92
                        radiusX: 9; radiusY: 9
                        useLargeArc: false
                        direction: ArcPath.Clockwise
                    }
                }
                ShapePath {
                    fillColor: Skin.kraft
                    strokeColor: "transparent"
                    strokeWidth: 0
                    PathMove { x: 24.0; y: 15.15 }
                    PathLine { x: 19.61; y: 10.68 }
                    PathLine { x: 24.49; y: 8.90 }
                    PathLine { x: 24.0; y: 15.15 }
                }
                ShapePath {
                    strokeColor: Skin.kraft
                    strokeWidth: 2
                    fillColor: "transparent"
                    PathMove { x: 22.46; y: 17.08 }
                    PathArc {
                        x: 5.54; y: 17.08
                        radiusX: 9; radiusY: 9
                        useLargeArc: false
                        direction: ArcPath.Clockwise
                    }
                }
                ShapePath {
                    fillColor: Skin.kraft
                    strokeColor: "transparent"
                    strokeWidth: 0
                    PathMove { x: 4.0; y: 12.85 }
                    PathLine { x: 8.39; y: 17.32 }
                    PathLine { x: 3.51; y: 19.10 }
                    PathLine { x: 4.0; y: 12.85 }
                }
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Capture.facing = Capture.facing === "front" ? "rear" : "front"
            }
        }

        // Step 3: shutter, blink, and thumbnail in one lower-left group, to the
        // right of the flip drawing (the only lens control). The Photo/Video
        // mode strip stays above the shutter so a tap acts on the showing mode.
        Row {
            id: captureGroup
            anchors.left: parent.left
            anchors.leftMargin: Theme.pageInset
            anchors.verticalCenter: parent.verticalCenter
            spacing: 20

            Image {
                objectName: "cameraLastStill"
                anchors.verticalCenter: parent.verticalCenter
                width: 48
                height: 48
                visible: Capture.lastStillUrl.length > 0
                source: Capture.lastStillUrl
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                Rectangle {
                    anchors.fill: parent
                    color: "transparent"
                    border.color: Skin.kraft
                    border.width: 1
                }
                MouseArea {
                    objectName: "cameraLastStillTap"
                    anchors.fill: parent
                    onClicked: cameraView.lastStillActivated()
                }
            }

            Item {
                anchors.verticalCenter: parent.verticalCenter
                width: 88
                height: 108
                Text {
                    objectName: "cameraRecording"
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    text: "Rec"
                    visible: Capture.state === "recording"
                    color: Skin.kraft
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.weight: Font.DemiBold
                }
                Text {
                    objectName: "cameraRemain"
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    anchors.topMargin: 20
                    text: parent.formatRemain(Capture.clipRemainS)
                    visible: Capture.state === "recording"
                    color: Skin.kraft
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.weight: Font.DemiBold
                }
                function formatRemain(s) {
                    var m = Math.floor(s / 60)
                    var sec = s % 60
                    return m + ":" + (sec < 10 ? "0" : "") + sec
                }

                Rectangle {
                    id: shutter
                    objectName: "cameraShutter"
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    width: 64
                    height: 64
                    radius: 32
                    color: Capture.state === "recording" ? Skin.navy : Skin.kraft
                    border.color: Capture.state === "recording" ? Skin.kraft : Skin.navy
                    border.width: 3
                    // Step 3: a tap takes or stops the mode that is showing. A
                    // long press must not start video - recording begins only on
                    // a tap in video mode, never on a hold.
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (Capture.mode === "video") {
                                if (Capture.state === "recording")
                                    Capture.stopVideo()
                                else
                                    Capture.startVideo()
                            } else {
                                Capture.takePhoto()
                            }
                        }
                    }
                }
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                Text {
                    text: "Photo"
                    color: Capture.mode === "photo" ? Skin.cameraChoiceOn : Skin.cameraChoiceOff
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(18)
                    font.weight: Font.DemiBold
                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -16
                        onClicked: Capture.mode = "photo"
                    }
                }
                Text {
                    text: "Video"
                    color: Capture.mode === "video" ? Skin.cameraChoiceOn : Skin.cameraChoiceOff
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(18)
                    font.weight: Font.DemiBold
                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -16
                        onClicked: Capture.mode = "video"
                    }
                }
            }
        }
    }
}
