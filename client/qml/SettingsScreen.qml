pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// The settings control for the §2.7 skin-category map. One control: which
// skin goes with which category of times and events. Every row of the
// proposal table is one row here — including the two that propose none
// today, shown with None as their current choice — and the leave-by row,
// which stays a skin choice and cannot become a question.
//
// This file decides nothing and stores nothing. Every string paints as a
// Settings.* bind, choices go through Settings.setCategorySkin, the map owns
// the device-local file, and nothing here changes the running skin: a manual
// choice still holds, and look-lock is not this screen's business.
Item {
    id: screen
    objectName: "settingsScreen"
    signal backRequested()

    // One row shape for all eight categories, the way the four share slots
    // share one component. The current choice is read out of Settings each
    // time the map changes, so a tap repaints its own row at once.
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

        Row {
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

    // One flickable for the whole page, the shape TodayScreen.qml states: the
    // eight rows are the whole content and nothing scrolls inside them.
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
            x: Theme.pageInset
            y: Theme.pageInset
            width: page.width - Theme.pageInset * 2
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
