pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: retroView
    objectName: "memoriesRetroView"

    readonly property real columnWidth: Math.min(width, Theme.contentMaxWidth)
    readonly property real columnX: Math.round((width - columnWidth) / 2)

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: retroCol.implicitHeight + Theme.pageInset * 2
        clip: true

        Column {
            id: retroCol
            x: retroView.columnX + Theme.pageInset
            y: 12
            width: retroView.columnWidth - Theme.pageInset * 2
            spacing: 10

            Rectangle {
                objectName: "previewAnniversaryToggle"
                width: Math.max(160, previewToggleText.implicitWidth + 24)
                height: Math.max(36, Math.ceil(Theme.sp(28)))
                radius: 18
                color: Memories.resurfacedPreview ? Skin.tabChoiceOn : Skin.tabChoiceOff
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: previewToggleText
                    anchors.centerIn: parent
                    text: Memories.previewAnniversaryLabel
                    color: Memories.resurfacedPreview ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.bold: Memories.resurfacedPreview
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Memories.setAnniversaryPreview(!Memories.resurfacedPreview)
                }
            }

            Rectangle {
                objectName: "resurfacedCard"
                visible: Memories.resurfacedAvailable
                width: parent.width
                height: resurfCol.implicitHeight + 24
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: resurfCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 12
                    spacing: 8

                    Text {
                        objectName: "resurfacedHeadline"
                        width: parent.width
                        text: Memories.resurfacedHeadline
                        color: Skin.ink
                        font.family: Skin.fontSerif
                        font.pixelSize: Theme.sp(16)
                        font.weight: Font.Bold
                        wrapMode: Text.Wrap
                    }

                    Image {
                        width: parent.width
                        height: visible ? 180 : 0
                        visible: Memories.resurfacedHeroUrl.length > 0
                        source: Memories.resurfacedHeroUrl
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                    }

                    Text {
                        width: parent.width
                        visible: Memories.resurfacedSnippet.length > 0
                        text: Memories.resurfacedSnippet
                        color: Skin.muted
                        font.family: Skin.fontSerif
                        font.pixelSize: Theme.sp(14)
                        wrapMode: Text.Wrap
                    }
                }
            }

            VoyageStatsCard {
                width: parent.width
            }

            Text {
                text: Memories.spendReflectionLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.weight: Font.DemiBold
            }
            Rectangle {
                width: parent.width
                height: Math.max(54, spendField.implicitHeight + 16)
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                TextEdit {
                    id: spendField
                    objectName: "retroSpendField"
                    anchors.fill: parent
                    anchors.margins: 8
                    text: Memories.retroSpendText
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    wrapMode: TextEdit.Wrap
                }
            }

            Text {
                text: Memories.unwornItemsLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.weight: Font.DemiBold
            }
            Rectangle {
                width: parent.width
                height: Math.max(54, unwornField.implicitHeight + 16)
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                TextEdit {
                    id: unwornField
                    objectName: "retroUnwornField"
                    anchors.fill: parent
                    anchors.margins: 8
                    text: Memories.retroUnwornText
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    wrapMode: TextEdit.Wrap
                }
            }

            Text {
                text: Memories.topExcursionsLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.weight: Font.DemiBold
            }
            Rectangle {
                width: parent.width
                height: Math.max(54, excursionsField.implicitHeight + 16)
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                TextEdit {
                    id: excursionsField
                    objectName: "retroExcursionsField"
                    anchors.fill: parent
                    anchors.margins: 8
                    text: Memories.retroExcursionsText
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    wrapMode: TextEdit.Wrap
                }
            }

            Text {
                text: Memories.cabinVerdictLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.weight: Font.DemiBold
            }
            Rectangle {
                width: parent.width
                height: Math.max(54, cabinField.implicitHeight + 16)
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                TextEdit {
                    id: cabinField
                    objectName: "retroCabinField"
                    anchors.fill: parent
                    anchors.margins: 8
                    text: Memories.retroCabinText
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    wrapMode: TextEdit.Wrap
                }
            }

            Text {
                text: Memories.cashNoteLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.weight: Font.DemiBold
            }
            Rectangle {
                width: parent.width
                height: Math.max(54, cashField.implicitHeight + 16)
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                TextEdit {
                    id: cashField
                    objectName: "retroCashField"
                    anchors.fill: parent
                    anchors.margins: 8
                    text: Memories.retroCashText
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    wrapMode: TextEdit.Wrap
                }
            }

            Text {
                text: Memories.lessonsLearnedLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.weight: Font.DemiBold
            }
            Rectangle {
                width: parent.width
                height: Math.max(54, lessonsField.implicitHeight + 16)
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                TextEdit {
                    id: lessonsField
                    objectName: "retroLessonsField"
                    anchors.fill: parent
                    anchors.margins: 8
                    text: Memories.retroLessonsText
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    wrapMode: TextEdit.Wrap
                }
            }

            Row {
                width: parent.width
                spacing: 8

                Rectangle {
                    objectName: "saveRetroBtn"
                    width: (parent.width - 8) / 2
                    height: Math.max(42, Math.ceil(Theme.sp(32)))
                    radius: 6
                    color: Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Memories.saveRetroLabel
                        color: Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.saveRetrospective(
                            spendField.text,
                            unwornField.text,
                            excursionsField.text,
                            cabinField.text,
                            cashField.text,
                            lessonsField.text)
                    }
                }

                Rectangle {
                    objectName: "useRetroNextTimeBtn"
                    width: (parent.width - 8) / 2
                    height: Math.max(42, Math.ceil(Theme.sp(32)))
                    radius: 6
                    color: Skin.actionButtonOn

                    Text {
                        anchors.centerIn: parent
                        text: Memories.useNextTimeLabel
                        color: Skin.actionButtonOnText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.useRetrospectiveNextTime(
                            spendField.text,
                            unwornField.text,
                            excursionsField.text,
                            cabinField.text,
                            cashField.text,
                            lessonsField.text)
                    }
                }
            }

            Text {
                visible: Memories.retroStatusLine.length > 0
                text: Memories.retroStatusLine
                color: Skin.navy
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                font.weight: Font.DemiBold
            }
        }
    }
}
