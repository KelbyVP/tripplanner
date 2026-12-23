pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import TripPlanner.Skin

// `expand` is the only animated number so no coordinate is assigned by hand.
Popup {
    id: detailSheet
    required property Item page
    signal editRequested()

    parent: page
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    x: 0
    y: 0
    width: page.width
    height: page.height
    padding: 0
    background: null

    property real expand: 0

    property real originX: 0
    property real originY: 0
    property real originWidth: 0
    property real originHeight: 0

    readonly property real openWidth: Math.min(page.width - 32,
                                               Viewport.compact ? 360 : Theme.dialogMaxWidth)
    readonly property real openHeight: Math.min(sheetCol.implicitHeight + 36,
                                                page.height - 48)
    readonly property real openX: (page.width - detailSheet.openWidth) / 2
    readonly property real openY: (page.height - detailSheet.openHeight) / 2

    readonly property real contentOpacity:
        detailSheet.expand <= Theme.sheetFadeStart
        ? 0
        : (detailSheet.expand - Theme.sheetFadeStart) / (1 - Theme.sheetFadeStart)

    function between(a: real, b: real): real {
        return a + (b - a) * detailSheet.expand
    }

    function openFrom(row: Item) {
        const box = row.mapToItem(page, 0, 0, row.width, row.height)
        detailSheet.originX = box.x
        detailSheet.originY = box.y
        detailSheet.originWidth = box.width
        detailSheet.originHeight = box.height
        detailSheet.open()
    }

    enter: Transition {
        NumberAnimation {
            target: detailSheet
            property: "expand"
            from: 0
            to: 1
            duration: Theme.sheetOpenDuration
            easing.type: Theme.sheetOpenEasing
        }
    }
    exit: Transition {
        NumberAnimation {
            target: detailSheet
            property: "expand"
            from: 1
            to: 0
            duration: Theme.sheetCloseDuration
            easing.type: Theme.sheetCloseEasing
        }
    }

    Overlay.modal: Rectangle {
        color: Skin.scrim
        Behavior on opacity {
            NumberAnimation {
                duration: Theme.sheetScrimDuration
                easing.type: Theme.sheetOpenEasing
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: detailSheet.close()
    }

    Rectangle {
        id: card
        x: detailSheet.between(detailSheet.originX, detailSheet.openX)
        y: detailSheet.between(detailSheet.originY, detailSheet.openY)
        width: detailSheet.between(detailSheet.originWidth, detailSheet.openWidth)
        height: detailSheet.between(detailSheet.originHeight, detailSheet.openHeight)
        radius: 4
        color: Skin.card
        border.color: Skin.rule
        border.width: 1
        clip: true

        MouseArea {
            anchors.fill: parent
        }

        Item {
            anchors.centerIn: parent
            width: detailSheet.openWidth
            height: detailSheet.openHeight
            opacity: detailSheet.contentOpacity

            Flickable {
                id: sheetFlick
                objectName: "sheetFlick"
                anchors.fill: parent
                anchors.margins: 18
                contentWidth: width
                contentHeight: sheetCol.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentHeight > height

                Column {
                    id: sheetCol
                    width: sheetFlick.width
                    spacing: 10

                    JournalPhoto {
                        objectName: "occasionPhoto"
                        width: parent.width
                        heroUrl: Today.detailHeroSource
                        showStamp: false
                        showCaption: false
                        enableSwipe: false
                    }

                    Text {
                        width: parent.width
                        text: Today.detailTime
                        color: Skin.navy
                        font.family: Skin.fontSerif
                        font.pixelSize: Theme.sp(16)
                        font.weight: Font.Bold
                    }
                    Text {
                        width: parent.width
                        text: Today.detailName
                        color: Skin.ink
                        font.family: Skin.fontSerif
                        font.pixelSize: Theme.sp(22)
                        font.weight: Font.Bold
                        wrapMode: Text.WordWrap
                    }
                    Text {
                        width: parent.width
                        text: Today.detailBody
                        color: Skin.muted
                        font.family: Skin.fontSerif
                        font.pixelSize: Theme.sp(15)
                        wrapMode: Text.WordWrap
                    }

                    Row {
                        width: parent.width
                        spacing: 8
                        visible: Today.selectedCanEdit

                        Rectangle {
                            objectName: "occasionEditButton"
                            width: (parent.width - 8) / 2
                            height: Math.max(40, Math.ceil(Theme.sp(36)))
                            radius: 4
                            color: Skin.card
                            border.color: Skin.navy
                            border.width: 1

                            Text {
                                anchors.centerIn: parent
                                text: Today.editEventLabel
                                color: Skin.navy
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(14)
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    detailSheet.close()
                                    detailSheet.editRequested()
                                }
                            }
                        }

                        Rectangle {
                            objectName: "occasionDeleteButton"
                            width: (parent.width - 8) / 2
                            height: Math.max(40, Math.ceil(Theme.sp(36)))
                            radius: 4
                            color: Skin.card
                            border.color: Skin.penRed
                            border.width: 1

                            Text {
                                anchors.centerIn: parent
                                text: Today.deleteEventLabel
                                color: Skin.penRed
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(14)
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    if (Today.deleteSelectedEvent())
                                        detailSheet.close()
                                }
                            }
                        }
                    }

                    Item { width: 1; height: 6 }

                    Rectangle {
                        width: parent.width
                        height: 44
                        radius: 4
                        color: Skin.penRed
                        Text {
                            anchors.centerIn: parent
                            text: Today.closeLabel
                            color: Skin.frame
                            font.family: Skin.fontSerif
                            font.pixelSize: Theme.sp(16)
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: detailSheet.close()
                        }
                    }
                }
            }
        }
    }
}
