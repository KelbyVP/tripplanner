import QtQuick
import TripPlanner.Skin

Item {
    id: photoBlock
    property url heroUrl: Today.heroSource
    property bool showStamp: true
    property bool showCaption: true
    property bool enableSwipe: true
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
            objectName: "postcardCaption"
            visible: photoBlock.showCaption
            x: 14
            y: Math.round(parent.width * 0.585)
            width: parent.width - 28
            text: Today.postcardCaption
            color: Skin.muted
            font.family: Skin.fontScript
            font.pixelSize: Theme.sp(20)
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
        visible: photoBlock.showStamp
        x: photoBlock.width - Theme.stampWidth - 20
        y: 34
        width: Theme.stampWidth
        height: Theme.stampHeight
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
            objectName: "stampCopy"
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.stampInnerInset
            spacing: 1

            Text {
                objectName: "stampPlace"
                width: parent.width
                text: Today.stampPlace
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
                font.weight: Font.Bold
                font.letterSpacing: 1.6
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
            }
            Text {
                objectName: "stampRegion"
                width: parent.width
                text: Today.stampRegion
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(9)
                font.weight: Font.Bold
                font.letterSpacing: 2.6
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
            }
            Text {
                objectName: "stampDate"
                width: parent.width
                text: Today.stampDate
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(10)
                font.weight: Font.Bold
                font.letterSpacing: 0.8
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }

    MouseArea {
        id: daySwipe
        anchors.fill: parent
        enabled: photoBlock.enableSwipe
        visible: photoBlock.enableSwipe
        // Steal only after the drag is horizontal. The parent Flickable
        // still owns a vertical flick.
        property real originX: 0
        property real originY: 0
        property bool horizontal: false
        preventStealing: horizontal

        onPressed: function(mouse) {
            originX = mouse.x
            originY = mouse.y
            horizontal = false
        }
        onPositionChanged: function(mouse) {
            if (horizontal)
                return
            var dx = mouse.x - originX
            var dy = mouse.y - originY
            if (Math.abs(dx) >= 8 && Math.abs(dx) > Math.abs(dy))
                horizontal = true
        }
        onReleased: function(mouse) {
            var dx = mouse.x - originX
            if (horizontal && dx <= -40)
                Today.selectNextDay()
            else if (horizontal && dx >= 40)
                Today.selectPrevDay()
            horizontal = false
        }
        onCanceled: horizontal = false
    }
}
