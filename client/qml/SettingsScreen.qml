pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// The settings control for the §2.7 skin-category map.
Item {
    id: screen
    objectName: "settingsScreen"
    signal backRequested()

    component CategoryRow: Column {
        id: rowRoot

        property string categoryId
        property string label

        readonly property var entry: {
            const rows = Settings.categories
            for (let i = 0; i < rows.length; ++i) {
                if (rows[i].id === rowRoot.categoryId)
                    return rows[i]
            }
            return null
        }

        spacing: 6

        Text {
            text: rowRoot.label
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(15)
            font.weight: Font.DemiBold
        }

        Text {
            text: rowRoot.entry && rowRoot.entry.skinName !== ""
                  ? rowRoot.entry.skinName : Settings.noneLabel
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
        }

        Flow {
            width: parent.width
            spacing: 6

            Repeater {
                model: Settings.skinChoices

                delegate: Rectangle {
                    id: chip

                    required property var modelData

                    width: chipLabel.implicitWidth + 20
                    height: 28
                    radius: 4
                    color: rowRoot.entry && rowRoot.entry.skinId === chip.modelData.id
                           ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: chipLabel
                        anchors.centerIn: parent
                        text: chip.modelData.name
                        color: rowRoot.entry && rowRoot.entry.skinId === chip.modelData.id
                               ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Settings.setCategorySkin(rowRoot.categoryId,
                                                            chip.modelData.id)
                    }
                }
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    Flickable {
        id: page
        objectName: "settingsPage"
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: column.height + Theme.pageInset * 2
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: column
            readonly property real colWidth: Math.min(page.width, Theme.contentMaxWidth) - Theme.pageInset * 2
            x: Math.round((page.width - colWidth) / 2)
            y: Theme.pageInset
            width: colWidth
            spacing: 14

            Text {
                objectName: "settingsBack"
                text: Settings.backLabel
                color: Skin.navy
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                font.weight: Font.DemiBold
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -8
                    onClicked: screen.backRequested()
                }
            }

            Text {
                objectName: "settingsTitle"
                width: parent.width
                text: Settings.mapTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(22)
            }

            CategoryRow {
                width: parent.width
                categoryId: "sun_day_atplace"
                label: Settings.sunDayAtplaceLabel
            }

            CategoryRow {
                width: parent.width
                categoryId: "sun_day_intransit"
                label: Settings.sunDayIntransitLabel
            }

            CategoryRow {
                width: parent.width
                categoryId: "bright_day_intransit"
                label: Settings.brightDayIntransitLabel
            }

            CategoryRow {
                width: parent.width
                categoryId: "indoor_day_dusk_any"
                label: Settings.indoorDayDuskLabel
            }

            CategoryRow {
                width: parent.width
                categoryId: "indoor_night_intransit"
                label: Settings.indoorNightIntransitLabel
            }

            CategoryRow {
                width: parent.width
                categoryId: "dark_night_atplace"
                label: Settings.darkNightAtplaceLabel
            }

            CategoryRow {
                width: parent.width
                categoryId: "dark_night_intransit"
                label: Settings.darkNightIntransitLabel
            }

            CategoryRow {
                width: parent.width
                categoryId: "leaveby_sun"
                label: Settings.leavebySunLabel
            }

            Text {
                objectName: "settingsReset"
                text: Settings.resetLabel
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                font.weight: Font.DemiBold
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -8
                    onClicked: Settings.resetMap()
                }
            }
        }
    }
}
