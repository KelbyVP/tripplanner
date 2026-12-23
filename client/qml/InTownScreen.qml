pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.InTown

// Brief 20 K25/K26/K35. Three honest states on this overlay: the empty plate,
// the on-device interview, and the pack-backed shortlist. QML computes
// nothing - every string arrives finished from InTown.
Rectangle {
    id: root
    objectName: "inTownScreen"
    color: Skin.kraft
    focus: true
    Keys.onEscapePressed: root.backRequested()

    signal backRequested()

    Item {
        id: contentColumn
        width: Math.min(parent.width, Theme.contentMaxWidth)
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter

        Text {
            id: intownBack
            objectName: "intownBack"
            x: Theme.pageInset
            y: Theme.sp(12)
            z: 3
            text: InTown.interviewBackLabel
            color: Skin.navy
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            font.weight: Font.DemiBold

            MouseArea {
                objectName: "intownBackTap"
                anchors.fill: parent
                anchors.margins: -8
                onClicked: root.backRequested()
            }
        }

        // K15/K25. Idle remains the locked empty plate.
        Text {
            objectName: "intownEmpty"
            anchors.centerIn: parent
            visible: InTown.isEmpty
            text: InTown.emptyLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
        }

        // K25. A window with no profile: "Tell us about you."
        Column {
            anchors.centerIn: parent
            spacing: Theme.sp(12)
            visible: !InTown.isEmpty && !InTown.hasProfile && !InTown.interviewActive

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: InTown.statusLine
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
            }

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: beginLabel.implicitWidth + 32
                height: Theme.sp(36)
                radius: 4
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: beginLabel
                    anchors.centerIn: parent
                    text: InTown.beginLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: InTown.beginInterview()
                }
            }
        }

        // K3. One question per plate, driven by the pack.
        Column {
            id: interviewPlate
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.pageInset
            spacing: Theme.sp(14)
            visible: InTown.interviewActive

            Text {
                width: parent.width
                text: InTown.interviewPrompt
                wrapMode: Text.WordWrap
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(18)
            }

            Text {
                text: InTown.progressLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
            }

            Flow {
                width: parent.width
                spacing: Theme.sp(8)
                visible: InTown.interviewType === "chips" || InTown.interviewType === "rank"

                Repeater {
                    model: InTown.interviewChips

                    delegate: Rectangle {
                        id: chip
                        required property var modelData

                        width: chipRow.implicitWidth + 24
                        height: Theme.sp(32)
                        radius: 4
                        color: chip.modelData.selected ? Skin.intownSelected : Skin.intownIdle
                        border.color: chip.modelData.selected ? Skin.intownSelectedEdge : Skin.intownIdleEdge
                        border.width: 1

                        Row {
                            id: chipRow
                            anchors.centerIn: parent
                            spacing: 4

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                visible: chip.modelData.badge.length > 0
                                text: chip.modelData.badge
                                color: Skin.navy
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: chip.modelData.label
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: InTown.toggleInterviewChip(chip.modelData.label)
                        }
                    }
                }
            }

            Flow {
                width: parent.width
                spacing: Theme.sp(8)
                visible: InTown.interviewType === "choice"

                Repeater {
                    model: InTown.interviewOptionLabels

                    delegate: Rectangle {
                        id: option
                        required property string modelData

                        width: optionLabel.implicitWidth + 24
                        height: Theme.sp(32)
                        radius: 4
                        color: Skin.card
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: optionLabel
                            anchors.centerIn: parent
                            text: option.modelData
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: InTown.setInterviewChoice(option.modelData)
                        }
                    }
                }
            }

            Row {
                spacing: Theme.sp(10)
                visible: InTown.interviewType === "number"

                Rectangle {
                    width: Theme.sp(32)
                    height: Theme.sp(32)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: InTown.interviewMinusLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(16)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: InTown.setInterviewNumber(InTown.interviewNumberValue() - 5)
                    }
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: InTown.interviewNumberValue()
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(16)
                }

                Rectangle {
                    width: Theme.sp(32)
                    height: Theme.sp(32)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: InTown.interviewPlusLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(16)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: InTown.setInterviewNumber(InTown.interviewNumberValue() + 5)
                    }
                }
            }

            TextInput {
                width: parent.width
                visible: InTown.interviewType === "text"
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                onEditingFinished: InTown.setInterviewText(text)
            }

            Row {
                spacing: Theme.sp(8)

                Rectangle {
                    width: backLabel.implicitWidth + 24
                    height: Theme.sp(32)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: backLabel
                        anchors.centerIn: parent
                        text: InTown.interviewBackLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: InTown.backInterviewQuestion()
                    }
                }

                Rectangle {
                    width: nextLabel.implicitWidth + 24
                    height: Theme.sp(32)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: nextLabel
                        anchors.centerIn: parent
                        text: InTown.interviewNextLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: InTown.nextInterviewQuestion()
                    }
                }

                Rectangle {
                    width: doneLabel.implicitWidth + 24
                    height: Theme.sp(32)
                    radius: 4
                    color: Skin.kraft
                    border.color: Skin.ink
                    border.width: 1
                    visible: InTown.interviewQuestionNumber === InTown.interviewQuestionCount

                    Text {
                        id: doneLabel
                        anchors.centerIn: parent
                        text: InTown.interviewDoneLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: InTown.finishInterview()
                    }
                }
            }
        }

        // K23/K35. One shortlist per place window: drawn plates, one ballot.
        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: intownBack.bottom
            anchors.bottom: parent.bottom
            anchors.margins: Theme.pageInset
            anchors.topMargin: Theme.sp(10)
            spacing: Theme.sp(10)
            visible: InTown.shortlistReady && InTown.hasProfile && !InTown.interviewActive

            Item {
                id: headingRow
                width: parent.width
                height: Math.max(headingColumn.height, retakeButton.height)

                Column {
                    id: headingColumn
                    anchors.left: parent.left
                    spacing: 2

                    Text {
                        text: InTown.placeHeading
                        color: Skin.ink
                        font.family: Skin.fontSerif
                        font.pixelSize: Theme.sp(20)
                    }

                    Text {
                        visible: InTown.heroLine.length > 0
                        text: InTown.heroLine
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                    }

                    Row {
                        spacing: 6
                        visible: InTown.effectiveAshoreLine.length > 0

                        Text {
                            objectName: "intownEffectiveAshore"
                            anchors.verticalCenter: parent.verticalCenter
                            text: InTown.effectiveAshoreLine
                            color: Skin.navy
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                        }

                        Rectangle {
                            objectName: "intownBreakdownToggle"
                            width: Math.max(22, Math.ceil(Theme.sp(20)))
                            height: Math.max(22, Math.ceil(Theme.sp(20)))
                            radius: height / 2
                            color: Skin.card
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                anchors.centerIn: parent
                                text: InTown.breakdownButtonLabel
                                color: Skin.navy
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                                font.weight: Font.Bold
                            }

                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -6
                                onClicked: InTown.toggleBreakdown()
                            }
                        }
                    }

                    Text {
                        objectName: "intownBreakdownLine"
                        visible: InTown.breakdownOpen && InTown.ashoreBreakdownLine.length > 0
                        width: headingRow.width - retakeButton.width - 12
                        wrapMode: Text.WordWrap
                        text: InTown.ashoreBreakdownLine
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                    }
                }

                Rectangle {
                    id: retakeButton
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: retakeLabel.implicitWidth + 20
                    height: Theme.sp(28)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: retakeLabel
                        anchors.centerIn: parent
                        text: InTown.retakeLabel
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: InTown.retakeInterview()
                    }
                }
            }

            Text {
                id: statusText
                text: InTown.statusLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
            }

            Rectangle {
                id: splitBanner
                objectName: "intownPartySplit"
                visible: InTown.partySplitLine.length > 0
                width: parent.width
                height: splitText.implicitHeight + 16
                radius: 4
                color: Skin.card
                border.color: Skin.navy
                border.width: 1

                Text {
                    id: splitText
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 10
                    wrapMode: Text.WordWrap
                    text: InTown.partySplitLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }
            }

            ListView {
                id: shortlist
                objectName: "intownShortlist"
                width: parent.width
                height: Math.max(0, parent.height - headingRow.height - statusText.height
                                    - (splitBanner.visible ? splitBanner.height + Theme.sp(10) : 0)
                                    - 2 * Theme.sp(14))
                clip: true
                spacing: Theme.sp(8)
                boundsBehavior: Flickable.StopAtBounds
                model: InTown.cards

                delegate: Rectangle {
                    id: plate
                    required property string optionId
                    required property string name
                    required property string glyph
                    required property string durationLine
                    required property string costLine
                    required property string fitLine
                    required property int rank
                    required property string mark
                    required property bool greyed

                    width: shortlist.width
                    height: Theme.sp(56)
                    radius: 6
                    color: plate.mark === "cant" ? Skin.intownSelected : Skin.intownIdle
                    border.color: plate.rank > 0 ? Skin.intownRankedEdge : Skin.intownIdleEdge
                    border.width: 1
                    opacity: plate.greyed ? 0.45 : 1

                    Row {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.sp(12)
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.sp(12)
                        spacing: Theme.sp(10)

                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.sp(32)
                            height: Theme.sp(32)
                            radius: 4
                            color: Skin.kraft

                            Text {
                                anchors.centerIn: parent
                                text: plate.glyph
                                color: Skin.ink
                                font.family: Skin.fontSerif
                                font.pixelSize: Theme.sp(15)
                            }
                        }

                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 1
                            width: parent.width - Theme.sp(120)

                            Text {
                                width: parent.width
                                text: plate.name
                                elide: Text.ElideRight
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(14)
                            }

                            Text {
                                text: plate.durationLine + "  " + plate.costLine
                                color: Skin.muted
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                            }
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: plate.fitLine.length > 0
                            text: plate.fitLine
                            color: plate.fitLine === "Too far" ? Skin.intownTooFar : Skin.intownFit
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: plate.rank > 0
                            text: plate.rank
                            color: Skin.navy
                            font.family: Skin.fontSerif
                            font.pixelSize: Theme.sp(20)
                        }

                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 4

                            Rectangle {
                                width: cantLabel.implicitWidth + 14
                                height: Theme.sp(22)
                                radius: 3
                                color: Skin.kraft
                                border.color: Skin.penRed
                                border.width: 1

                                Text {
                                    id: cantLabel
                                    anchors.centerIn: parent
                                    text: InTown.cantLabel
                                    color: Skin.penRed
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(10)
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: InTown.cantCard(plate.optionId)
                                }
                            }

                            Rectangle {
                                width: skipLabel.implicitWidth + 14
                                height: Theme.sp(22)
                                radius: 3
                                color: Skin.kraft
                                border.color: Skin.rule
                                border.width: 1

                                Text {
                                    id: skipLabel
                                    anchors.centerIn: parent
                                    text: InTown.skipLabel
                                    color: Skin.muted
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(10)
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: InTown.skipCard(plate.optionId)
                                }
                            }
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        z: -1
                        onClicked: InTown.tapCard(plate.optionId)
                    }
                }
            }
        }
    }
}
