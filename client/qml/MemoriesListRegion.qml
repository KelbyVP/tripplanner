pragma ComponentBehavior: Bound
import QtQuick
import QtMultimedia
import TripPlanner.Skin
import TripPlanner.Memories

Flickable {
    id: library
    objectName: "memoriesList"
    property bool offerVisible: false
    property real offerHeight: 0
    property var model: Memories.items
    visible: !Memories.trashOpen
    width: parent.width
    // The photo list's bottom clears the Drive offer: the flickable
    // gives up the offer's height plus one gap, and hugs its content
    // when the library is short, so the offer sits right under
    // "Nothing captured." on an empty library.
    height: Math.min(
        parent.height - y - (offerVisible
            ? offerHeight + parent.spacing : 0),
        Math.max(grid.implicitHeight, 0))
    contentWidth: width
    contentHeight: grid.implicitHeight
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    Flow {
        id: grid
        objectName: "memoriesGrid"
        width: library.width
        spacing: 4

        Repeater {
            model: Memories.items
            delegate: Item {
                id: row
                required property int index
                required property string id
                required property string kind
                required property string kindLabel
                required property string poster
                required property string fileUrl
                required property string transcript
                required property string dayDate
                required property bool isHeader

                readonly property int tile: Math.floor((grid.width - 8) / 3)
                property bool playing: false
                width: row.isHeader ? grid.width : row.tile
                // memories-layout-1002: a day header is one 32px line,
                // not a 64px band.
                height: row.isHeader ? 32 : row.tile

        Text {
            id: dayHeader
            objectName: "memoriesDayTitle"
            visible: row.isHeader
            anchors.verticalCenter: parent.verticalCenter
            text: Memories.dayHeading(row.dayDate)
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            // Real tap target (finding 16): the day title opens the day's
            // first picture instead of reading as decoration.
            MouseArea {
                objectName: "memoriesDayTitleTap"
                anchors.fill: parent
                anchors.margins: -4
                onClicked: Memories.openDay(row.dayDate)
            }
        }

        // The bin's toggle is the can at the end of the first day line
        // (memories-layout-1002, finding 8): a 44px target drawing the
        // can in the colour-blind-safe vermilion, never the word
        // Trash. It shows only while the trash exists.
        Canvas {
            id: can
            objectName: "memoriesCan"
            visible: row.isHeader && row.index === 0
                && !Memories.trashOpen && Memories.trashCount > 0
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 44
            height: 44
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.strokeStyle = Skin.binCanStroke
                ctx.lineWidth = 2
                ctx.lineCap = "round"
                ctx.beginPath()
                ctx.moveTo(10, 18)
                ctx.lineTo(34, 18)
                ctx.moveTo(18, 18)
                ctx.lineTo(18, 14)
                ctx.lineTo(26, 14)
                ctx.lineTo(26, 18)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(12, 21)
                ctx.lineTo(15, 41)
                ctx.lineTo(29, 41)
                ctx.lineTo(32, 21)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(19, 26)
                ctx.lineTo(19, 37)
                ctx.moveTo(25, 26)
                ctx.lineTo(25, 37)
                ctx.stroke()
            }
            Component.onCompleted: requestPaint()
            MouseArea {
                objectName: "memoriesCanTap"
                anchors.fill: parent
                onClicked: Memories.openTrash()
            }
        }

        // Share on the day header (fail-closed via shareDayEnabled),
        // left of the can on the first line.
        Text {
            objectName: "memoriesShareDay"
            visible: row.isHeader && !Memories.trashOpen && Memories.shareDayEnabled
            anchors.right: can.visible ? can.left : parent.right
            anchors.top: parent.top
            text: Memories.shareDayLabel
            color: Skin.ink
            opacity: Memories.shareDayEnabled ? 1 : 0.4
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            MouseArea {
                objectName: "memoriesShareDayTap"
                anchors.fill: parent
                anchors.margins: -4
                onClicked: Memories.shareDay(row.dayDate)
            }
        }

        Image {
            id: thumb
            objectName: "memoriesRowThumb"
            visible: !row.isHeader && row.poster.length > 0
            anchors.fill: parent
            anchors.margins: 2
            source: row.poster
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
        }

        MediaPlayer {
            id: tileVoice
            objectName: "memoriesRowVoice"
            audioOutput: AudioOutput {}
            source: row.kind === "voice" ? row.fileUrl : ""
            onPlaybackStateChanged: {
                if (tileVoice.playbackState === MediaPlayer.StoppedState && row.playing)
                    row.playing = false
            }
        }

        // Voice tiles have no poster; show the stored transcript.
        Text {
            visible: !row.isHeader && row.kind === "voice"
            anchors.centerIn: parent
            width: parent.width - 8
            height: parent.height - 8
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: row.transcript.length > 0 ? row.transcript : row.kindLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            wrapMode: Text.Wrap
            elide: Text.ElideRight
        }

        Rectangle {
            visible: !row.isHeader
            anchors.fill: parent
            anchors.margins: 2
            color: "transparent"
            border.color: Skin.navy
            border.width: 1
        }

        Text {
            visible: !row.isHeader && row.poster.length === 0 && row.kind !== "voice"
            anchors.centerIn: parent
            width: parent.width - 8
            horizontalAlignment: Text.AlignHCenter
            text: row.kindLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            elide: Text.ElideRight
        }

        // Play mark on a video tile (finding 16). A triangle over the
        // poster; the tap opens the detail, where the clip plays.
        Canvas {
            id: tilePlayMark
            objectName: "memoriesRowPlayMark"
            visible: !row.isHeader && row.kind === "video"
            anchors.centerIn: parent
            width: 36
            height: 36
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.fillStyle = "rgba(0,0,0,0.55)"
                ctx.beginPath()
                ctx.arc(width / 2, height / 2, 18, 0, 2 * Math.PI)
                ctx.fill()
                ctx.fillStyle = "white"
                ctx.beginPath()
                ctx.moveTo(14, 10)
                ctx.lineTo(27, 18)
                ctx.lineTo(14, 26)
                ctx.closePath()
                ctx.fill()
            }
            Component.onCompleted: requestPaint()
        }

        MouseArea {
            objectName: "memoriesThumbTap"
            anchors.fill: parent
            enabled: !row.isHeader
            onClicked: {
                if (row.kind === "video") {
                    Memories.select(row.id)
                } else if (row.kind === "voice") {
                    if (row.playing) { tileVoice.stop(); row.playing = false }
                    else { tileVoice.play(); row.playing = true }
                } else {
                    Memories.select(row.id)
                }
            }
        }
            }
        }
    }
}
