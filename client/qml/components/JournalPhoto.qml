import QtQuick
import TripPlanner

Item {
    id: photoBlock
    property url heroUrl: Today.heroSource
    height: polaroid.height + 12

    Rectangle {
        id: polaroid
        anchors.centerIn: parent
        width: photoBlock.width - 10
        height: Math.round(width * 0.73)
        color: Skin.frame
        rotation: -2.2

        // K19 tier 3: a flat plate in the frame colour, so a missing
        // image never leaves an empty hole under the tape.
        Rectangle {
            id: plate
            objectName: "heroPlate"
            x: 11
            y: 11
            width: parent.width - 22
            height: Math.round(parent.width * 0.516)
            color: Skin.frame
        }

        Image {
            id: hero
            objectName: "heroImage"
            x: plate.x
            y: plate.y
            width: plate.width
            height: plate.height
            source: photoBlock.heroUrl
            fillMode: Image.PreserveAspectCrop
            verticalAlignment: Image.AlignVCenter
            asynchronous: true
        }

        Text {
            x: 14
            y: Math.round(parent.width * 0.585)
            width: parent.width - 28
            text: Today.postcardCaption
            color: Skin.muted
            font.family: Skin.fontSerif
            font.pixelSize: 15
            elide: Text.ElideRight
        }
    }

    // Tape at two corners. Both strips are decoration, so both may
    // tilt; no glyph sits on either one.
    Rectangle {
        x: -12
        y: 4
        width: 78
        height: 24
        color: Skin.tape
        opacity: 0.78
        rotation: -34
    }
    Rectangle {
        x: photoBlock.width - 64
        y: -2
        width: 78
        height: 24
        color: Skin.tape
        opacity: 0.78
        rotation: 32
    }

    // The passport stamp. The fill is opaque and sits behind the
    // border and text, so contrast_check.py measures the colour the
    // viewer sees (K20). The stamp item itself has no opacity.
    Item {
        id: stamp
        objectName: "stamp"
        x: photoBlock.width - 152
        y: 34
        width: 132
        height: 62
        rotation: -9

        Rectangle {
            id: stampScrim
            objectName: "stampScrim"
            anchors.fill: parent
            color: Skin.stampFill
            opacity: 1.0
        }
        Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.color: Skin.penRed
            border.width: 3
            radius: 4
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 5
            color: "transparent"
            border.color: Skin.penRed
            border.width: 1
            radius: 2
        }
        Column {
            anchors.centerIn: parent
            spacing: 1

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Today.stampPlace
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: 15
                font.weight: Font.Bold
                font.letterSpacing: 1.6
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Today.stampRegion
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: 9
                font.weight: Font.Bold
                font.letterSpacing: 2.6
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Today.stampDate
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: 10
                font.weight: Font.Bold
                font.letterSpacing: 0.8
            }
        }
    }
}
