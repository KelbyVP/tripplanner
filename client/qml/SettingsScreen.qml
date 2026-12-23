pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// The settings control for the §2.7 skin-category map, automatic proposal
// toggle, device & media storage management, and trip invite minting.
Item {
    id: screen
    objectName: "settingsScreen"
    signal backRequested()

    focus: true
    Keys.onEscapePressed: screen.backRequested()

    Component.onCompleted: Settings.refreshStorage()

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
                    height: Math.max(28, Math.ceil(Theme.sp(24)))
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

            // Automatic Skin Proposal toggle (§2.7).
            Rectangle {
                objectName: "settingsAutoProposalCard"
                width: parent.width
                height: Math.max(48, autoToggleRow.height + 16)
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Item {
                    id: autoToggleRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 12
                    height: Math.max(autoTitle.implicitHeight, autoChip.height)

                    Text {
                        id: autoTitle
                        anchors.left: parent.left
                        anchors.right: autoChip.left
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: Settings.autoProposalTitle
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    Rectangle {
                        id: autoChip
                        objectName: "settingsAutoProposalToggle"
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: autoChipLabel.implicitWidth + 20
                        height: Math.max(30, Math.ceil(Theme.sp(24)))
                        radius: 4
                        color: Settings.autoSkinProposals
                               ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: autoChipLabel
                            anchors.centerIn: parent
                            text: Settings.autoSkinProposals
                                  ? Settings.autoProposalOnLabel
                                  : Settings.autoProposalOffLabel
                            color: Settings.autoSkinProposals
                                   ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Settings.autoSkinProposals = !Settings.autoSkinProposals
                        }
                    }
                }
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

            Rectangle {
                width: parent.width
                height: 1
                color: Skin.rule
            }

            // Devices & Storage Breakdown section.
            Text {
                objectName: "settingsDevicesTitle"
                width: parent.width
                text: Settings.devicesTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(20)
            }

            Text {
                objectName: "settingsStorageSummary"
                width: parent.width
                text: Settings.storageSummaryLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                wrapMode: Text.WordWrap
            }

            Column {
                id: deviceList
                objectName: "settingsDeviceList"
                width: parent.width
                spacing: 8

                Repeater {
                    model: Settings.devices

                    delegate: Rectangle {
                        id: devCard
                        required property var modelData
                        width: deviceList.width
                        height: Math.max(52, devInfoCol.implicitHeight + 16)
                        radius: 6
                        color: Skin.card
                        border.color: Skin.rule
                        border.width: 1

                        Column {
                            id: devInfoCol
                            anchors.left: parent.left
                            anchors.right: devActionBox.left
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.margins: 10
                            spacing: 2

                            Text {
                                width: parent.width
                                text: devCard.modelData.name
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(14)
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }

                            Text {
                                width: parent.width
                                visible: devCard.modelData.platform.length > 0
                                text: devCard.modelData.platform
                                color: Skin.muted
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                elide: Text.ElideRight
                            }
                        }

                        Item {
                            id: devActionBox
                            anchors.right: parent.right
                            anchors.rightMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            width: devBadgeText.visible
                                ? devBadgeText.implicitWidth
                                : (revokeBtn.visible ? revokeBtn.width : 0)
                            height: Math.max(30, Math.ceil(Theme.sp(24)))

                            Text {
                                id: devBadgeText
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                visible: devCard.modelData.current || devCard.modelData.revoked
                                text: devCard.modelData.current
                                    ? Settings.currentDeviceBadge
                                    : Settings.revokedDeviceBadge
                                color: Skin.muted
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                            }

                            Rectangle {
                                id: revokeBtn
                                objectName: "settingsRevokeDevice"
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                visible: !devCard.modelData.current && !devCard.modelData.revoked
                                width: revokeText.implicitWidth + 16
                                height: Math.max(30, Math.ceil(Theme.sp(24)))
                                radius: 4
                                color: Skin.kraft
                                border.color: Skin.penRed
                                border.width: 1

                                Text {
                                    id: revokeText
                                    anchors.centerIn: parent
                                    text: Settings.revokeDeviceLabel
                                    color: Skin.penRed
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(12)
                                    font.weight: Font.DemiBold
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: Settings.revokeDevice(devCard.modelData.id)
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: 1
                color: Skin.rule
            }

            // Invite Minting section.
            Text {
                objectName: "settingsInviteTitle"
                width: parent.width
                text: Settings.inviteTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(20)
            }

            Flow {
                width: parent.width
                spacing: 6

                Repeater {
                    model: Settings.inviteScopes

                    delegate: Rectangle {
                        id: scopeChip
                        required property var modelData
                        width: scopeLabel.implicitWidth + 20
                        height: Math.max(30, Math.ceil(Theme.sp(24)))
                        radius: 4
                        color: Settings.selectedInviteScope === scopeChip.modelData.id
                               ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: scopeLabel
                            anchors.centerIn: parent
                            text: scopeChip.modelData.label
                            color: Settings.selectedInviteScope === scopeChip.modelData.id
                                   ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Settings.selectedInviteScope = scopeChip.modelData.id
                        }
                    }
                }
            }

            Rectangle {
                objectName: "settingsMintInvite"
                width: mintText.implicitWidth + 28
                height: Math.max(40, Math.ceil(Theme.sp(34)))
                radius: 6
                color: Skin.navy

                Text {
                    id: mintText
                    anchors.centerIn: parent
                    text: Settings.mintInviteLabel
                    color: Skin.frame
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Settings.mintInvite()
                }
            }

            Rectangle {
                objectName: "settingsMintedCodeCard"
                visible: Settings.mintedInviteCode.length > 0
                width: parent.width
                height: mintedCol.implicitHeight + 20
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: mintedCol
                    x: 12
                    y: 10
                    width: parent.width - 24
                    spacing: 4

                    Text {
                        objectName: "settingsMintedCode"
                        width: parent.width
                        text: Settings.mintedInviteCode
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(18)
                        font.weight: Font.Bold
                    }

                    Text {
                        width: parent.width
                        visible: Settings.mintedInviteMeta.length > 0
                        text: Settings.mintedInviteMeta
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                }
            }
        }
    }
}
