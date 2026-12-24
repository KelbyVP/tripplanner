pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: search
    objectName: "personSearch"
    visible: Memories.searchOpen

    readonly property real columnWidth: Math.min(width, Theme.contentMaxWidth)
    readonly property real columnX: Math.round((width - columnWidth) / 2)

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
        MouseArea {
            anchors.fill: parent
            onClicked: {}
        }
    }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: bodyCol.implicitHeight + Theme.pageInset * 2
        clip: true

        Column {
            id: bodyCol
            x: search.columnX + Theme.pageInset
            y: Theme.pageInset
            width: search.columnWidth - Theme.pageInset * 2
            spacing: 10

            Item {
                width: parent.width
                height: Math.max(36, Math.ceil(Theme.sp(28)))

                Text {
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    text: Memories.peopleTabLabel
                    color: Skin.ink
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(18)
                    font.weight: Font.Bold
                }

                Rectangle {
                    objectName: "personSearchClose"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(68, closeText.implicitWidth + 20)
                    height: Math.max(34, Math.ceil(Theme.sp(26)))
                    radius: 6
                    color: Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: closeText
                        anchors.centerIn: parent
                        text: Memories.backLabel
                        color: Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.closeSearch()
                    }
                }
            }

            Text {
                text: Memories.scopeLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.weight: Font.DemiBold
            }

            Row {
                width: parent.width
                spacing: 8

                Rectangle {
                    objectName: "scopePillPersonal"
                    readonly property bool active: Memories.scopeName === "personal" || Memories.scopeName.length === 0
                    width: (parent.width - 16) / 3
                    height: Math.max(36, Math.ceil(Theme.sp(28)))
                    radius: 18
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Memories.personalScopeLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.setScope("personal")
                    }
                }

                Rectangle {
                    objectName: "scopePillCouple"
                    readonly property bool active: Memories.scopeName === "couple"
                    width: (parent.width - 16) / 3
                    height: Math.max(36, Math.ceil(Theme.sp(28)))
                    radius: 18
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Memories.coupleScopeLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.setScope("couple")
                    }
                }

                Rectangle {
                    objectName: "scopePillTrip"
                    readonly property bool active: Memories.scopeName === "trip"
                    width: (parent.width - 16) / 3
                    height: Math.max(36, Math.ceil(Theme.sp(28)))
                    radius: 18
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Memories.tripScopeLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.setScope("trip")
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: Math.max(42, Math.ceil(Theme.sp(32)))
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    visible: personInput.text.length === 0
                    text: Memories.personNamePlaceholder
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                }

                TextInput {
                    id: personInput
                    objectName: "personIdInput"
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    verticalAlignment: TextInput.AlignVCenter
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    clip: true
                }
            }

            Row {
                width: parent.width
                spacing: 8

                Rectangle {
                    objectName: "personFindButton"
                    width: (parent.width - 8) / 2
                    height: Math.max(40, Math.ceil(Theme.sp(30)))
                    radius: 6
                    color: Skin.actionButtonOn

                    Text {
                        anchors.centerIn: parent
                        text: Memories.findPersonLabel
                        color: Skin.actionButtonOnText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.findPerson(personInput.text)
                    }
                }

                Rectangle {
                    objectName: "personEnrollButton"
                    width: (parent.width - 8) / 2
                    height: Math.max(40, Math.ceil(Theme.sp(30)))
                    radius: 6
                    color: Memories.selectedEnrollCount > 0 ? Skin.actionButtonOn : Skin.actionButtonOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Memories.enrollLabel
                        color: Memories.selectedEnrollCount > 0 ? Skin.actionButtonOnText : Skin.actionButtonOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.enrollSelectedCaptures(personInput.text)
                    }
                }
            }

            Text {
                text: Memories.enrollPromptLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
            }

            Text {
                visible: Memories.enrollStatusLine.length > 0
                text: Memories.enrollStatusLine
                color: Skin.navy
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                font.weight: Font.DemiBold
            }

            ListView {
                objectName: "personEnrollCandidates"
                width: parent.width
                height: Math.max(84, Math.ceil(Theme.sp(68)))
                orientation: ListView.Horizontal
                spacing: 8
                clip: true
                model: Memories.enrollCandidates
                delegate: Rectangle {
                    id: candTile
                    required property string id
                    required property string poster
                    required property string caption
                    required property bool preselected
                    width: Math.max(76, Math.ceil(Theme.sp(60)))
                    height: ListView.view.height
                    radius: 6
                    color: candTile.preselected ? Skin.intownSelected : Skin.intownIdle
                    border.color: candTile.preselected ? Skin.intownSelectedEdge : Skin.intownIdleEdge
                    border.width: candTile.preselected ? 2 : 1
                    clip: true

                    Image {
                        anchors.fill: parent
                        anchors.margins: 3
                        source: candTile.poster
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        visible: candTile.poster.length > 0
                    }

                    Text {
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 4
                        text: candTile.caption
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(10)
                        elide: Text.ElideRight
                        visible: candTile.poster.length === 0
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.toggleEnrollCandidate(candTile.id)
                    }
                }
            }

            Text {
                objectName: "noMatchLine"
                text: Memories.noMatchLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                visible: Memories.noMatchLine.length > 0
            }

            ListView {
                objectName: "personMatches"
                width: parent.width
                height: Math.max(200, contentHeight)
                interactive: false
                spacing: 8
                clip: true
                model: Memories.matches
                delegate: Rectangle {
                    id: matchRow
                    required property string id
                    required property string kindLabel
                    required property string poster
                    required property string caption
                    required property string dayDate
                    required property string groupId
                    width: ListView.view.width
                    height: Math.max(64, Math.ceil(Theme.sp(48)))
                    radius: 6
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Image {
                        id: matchThumb
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        width: 48
                        height: 48
                        source: matchRow.poster
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        visible: matchRow.poster.length > 0
                    }

                    Column {
                        anchors.left: matchThumb.visible ? matchThumb.right : parent.left
                        anchors.leftMargin: 10
                        anchors.right: confirmBtn.left
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 2

                        Text {
                            width: parent.width
                            text: matchRow.kindLabel
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Text {
                            width: parent.width
                            visible: matchRow.dayDate.length > 0
                            text: matchRow.dayDate
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            elide: Text.ElideRight
                        }
                    }

                    MouseArea {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.right: confirmBtn.left
                        onClicked: {
                            Memories.select(matchRow.id)
                            Memories.closeSearch()
                        }
                    }

                    Rectangle {
                        id: confirmBtn
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(72, confirmText.implicitWidth + 16)
                        height: Math.max(32, Math.ceil(Theme.sp(24)))
                        radius: 6
                        color: Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: confirmText
                            anchors.centerIn: parent
                            text: Memories.confirmMatchLabel
                            color: Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.confirmPersonMatch(matchRow.id, matchRow.groupId, personInput.text)
                        }
                    }
                }
            }
        }
    }
}
