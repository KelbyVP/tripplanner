pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Packing checklist. Every string arrives finished from Pack.
Item {
    id: screen
    objectName: "packScreen"
    readonly property bool showingEmpty: Pack.isEmpty

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    Text {
        objectName: "packEmpty"
        anchors.centerIn: parent
        width: parent.width - 48
        horizontalAlignment: Text.AlignHCenter
        visible: screen.showingEmpty
        text: Pack.emptyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
    }

    Column {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        visible: !screen.showingEmpty
        spacing: 8

        Text {
            objectName: "packTraveler"
            width: parent.width
            text: Pack.travelerLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            visible: Pack.travelerLabel.length > 0
        }

        Text {
            objectName: "packWriteMessage"
            width: parent.width
            text: Pack.writeMessage
            color: Skin.rule
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            visible: Pack.writeMessage.length > 0
        }

        Text {
            objectName: "packTake"
            width: parent.width
            text: Pack.takeLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
        }

        ListView {
            id: list
            objectName: "packList"
            width: parent.width
            height: parent.height - y
            clip: true
            model: Pack.lines
            boundsBehavior: Flickable.StopAtBounds

            header: Column {
                width: list.width
                spacing: 8

                Text {
                    objectName: "packGapBanner"
                    width: parent.width
                    text: Pack.gapBanner
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    visible: Pack.gapCount > 0
                }

                Repeater {
                    model: Pack.gaps
                    delegate: Text {
                        required property string reason
                        required property string whyLead
                        required property string whyRest
                        width: list.width
                        text: reason
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        wrapMode: Text.WordWrap
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Pack.openWhy(whyLead, whyRest)
                        }
                    }
                }
            }

            footer: Column {
                width: list.width
                spacing: 4
                Text {
                    objectName: "packLeave"
                    width: parent.width
                    text: Pack.leaveLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Pack.toggleLeave()
                    }
                }
                Repeater {
                    model: Pack.leaveOpen ? Pack.leaveOut : []
                    delegate: Text {
                        required property string name
                        width: list.width
                        text: name
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                    }
                }
            }

            delegate: Item {
                id: row
                required property string itemId
                required property string name
                required property bool packed
                required property bool worn
                required property int coverCount
                required property string whyLead
                required property string whyRest

                width: list.width
                height: Theme.diaryRowHeight

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 24
                    text: row.packed ? "✓" : ""
                    color: Skin.ink
                    font.pixelSize: Theme.sp(16)
                    opacity: (!Pack.canEdit || row.worn) ? 0.4 : 1
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 28
                    anchors.right: countLabel.left
                    anchors.rightMargin: 8
                    text: row.name
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(16)
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Text {
                    id: countLabel
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: whyMark.left
                    anchors.rightMargin: 8
                    text: row.coverCount
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }

                Text {
                    id: whyMark
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: parent.right
                    text: row.whyLead.length > 0 ? "?" : ""
                    color: Skin.ink
                    opacity: 0.4
                    font.pixelSize: Theme.sp(16)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        if (Pack.canEdit && !row.worn)
                            Pack.setPacked(row.itemId, !row.packed)
                        else
                            Pack.openWhy(row.whyLead, row.whyRest)
                    }
                }
            }
        }
    }

    Rectangle {
        objectName: "packWhy"
        visible: Pack.whyLead.length > 0
        anchors.fill: parent
        color: Skin.kraft
        opacity: 0.96
        MouseArea {
            anchors.fill: parent
            onClicked: Pack.closeWhy()
        }
        Column {
            anchors.centerIn: parent
            width: parent.width - 48
            spacing: 8
            Text {
                width: parent.width
                text: Pack.whyLead
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                wrapMode: Text.WordWrap
            }
            Text {
                width: parent.width
                text: Pack.whyRest
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                wrapMode: Text.WordWrap
                visible: Pack.whyRest.length > 0
            }
        }
    }
}
