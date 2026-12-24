pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Money

Rectangle {
    id: root
    width: parent ? parent.width : 360
    implicitHeight: mainCol.implicitHeight + 32
    color: Skin.card
    radius: 8
    border.color: Skin.rule
    border.width: 1

    property int currentIndex: 0
    property bool expanded: false
    property string activeWhyText: ""

    readonly property var currentPlan: (Money.currencyPlans.length > root.currentIndex)
                                       ? Money.currencyPlans[root.currentIndex]
                                       : null

    readonly property string currentCode: currentPlan ? String(currentPlan.currencyCode) : ""
    readonly property string targetText: currentPlan ? String(currentPlan.targetLine) : ""
    readonly property string dayCountText: currentPlan ? String(currentPlan.dayCountLine) : ""
    readonly property string portSummary: currentPlan ? String(currentPlan.portLine) : ""
    readonly property string activityText: currentPlan ? String(currentPlan.activityLine) : ""
    readonly property string reconciliationText: currentPlan ? String(currentPlan.reconciliationLine) : ""

    function applyActivityCash() {
        if (root.currentCode.length === 0)
            return
        const val = parseFloat(plannedActivityInput.text)
        if (!isNaN(val) && val >= 0)
            Money.setPlannedActivityCash(root.currentCode, val)
    }

    function logCashSpent() {
        if (root.currentCode.length === 0)
            return
        const val = parseFloat(cashSpentInput.text)
        if (!isNaN(val) && val > 0) {
            Money.recordCashSpent(root.currentCode, val)
            cashSpentInput.text = ""
        }
    }

    Column {
        id: mainCol
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        spacing: 12

        // Currency rail selector
        Flow {
            width: parent.width
            spacing: 8
            Repeater {
                model: Money.currencyPlans
                delegate: Rectangle {
                    id: tabBtn
                    required property int index
                    required property var modelData
                    width: Math.max(60, tabLabel.implicitWidth + 20)
                    height: Math.max(28, Math.ceil(Theme.sp(24)))
                    radius: 4
                    color: root.currentIndex === tabBtn.index ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: tabLabel
                        anchors.centerIn: parent
                        text: String(tabBtn.modelData.currencyCode)
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.currentIndex === tabBtn.index
                        color: root.currentIndex === tabBtn.index ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            root.currentIndex = tabBtn.index
                            root.activeWhyText = ""
                        }
                    }
                }
            }
        }

        // Hero numeral (The Answer)
        Text {
            id: heroText
            objectName: "envelopeTarget"
            text: root.targetText
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(36)
            font.bold: true
            color: Skin.ink
        }

        // Scope and port days summary
        Text {
            id: subText
            objectName: "envelopeDays"
            text: root.dayCountText
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            color: Skin.muted
        }

        // Ports list
        Text {
            id: portsText
            objectName: "envelopePorts"
            width: parent.width
            wrapMode: Text.WordWrap
            text: root.portSummary
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            color: Skin.ink
        }

        // Four glyph chips (K5)
        Flow {
            width: parent.width
            spacing: 6

            GlyphChip {
                glyph: "💶"
                label: "small notes"
                whyText: "Carry small denominations for street stalls, markets, and small purchases."
                onClicked: root.activeWhyText = (root.activeWhyText === whyText ? "" : whyText)
            }

            GlyphChip {
                glyph: "🏦"
                label: "order early"
                whyText: "Bank branches require 2-3 business days lead time to prepare foreign currency notes."
                onClicked: root.activeWhyText = (root.activeWhyText === whyText ? "" : whyText)
            }

            GlyphChip {
                glyph: "💳"
                label: "cards common"
                whyText: "Contactless card payments widely accepted in urban areas and major stores."
                onClicked: root.activeWhyText = (root.activeWhyText === whyText ? "" : whyText)
            }

            GlyphChip {
                glyph: "🪙"
                label: "round up"
                whyText: "Rounding up to next euro/pound coin is customary for quick services."
                onClicked: root.activeWhyText = (root.activeWhyText === whyText ? "" : whyText)
            }
        }

        Text {
            id: whyLine
            objectName: "envelopeWhy"
            width: parent.width
            wrapMode: Text.WordWrap
            visible: root.activeWhyText.length > 0
            text: root.activeWhyText
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            color: Skin.navy
        }

        // Expandable stacked split bar (K3, K4)
        Rectangle {
            id: splitBarContainer
            width: parent.width
            height: 14
            radius: 2
            color: Skin.kraft
            clip: true

            Row {
                anchors.fill: parent

                Rectangle {
                    width: splitBarContainer.width * (root.currentPlan ? Number(root.currentPlan.toursShare) : 0)
                    height: parent.height
                    color: Skin.ink
                }
                Rectangle {
                    width: splitBarContainer.width * (root.currentPlan ? Number(root.currentPlan.taxisShare) : 0)
                    height: parent.height
                    color: Skin.navy
                }
                Rectangle {
                    width: splitBarContainer.width * (root.currentPlan ? Number(root.currentPlan.tipsShare) : 0)
                    height: parent.height
                    color: Skin.rule
                }
                Rectangle {
                    width: splitBarContainer.width * (root.currentPlan ? Number(root.currentPlan.reserveShare) : 0)
                    height: parent.height
                    color: Skin.muted
                }
            }

            MouseArea {
                anchors.fill: parent
                onClicked: root.expanded = !root.expanded
            }
        }

        // Breakdown text details when expanded
        Column {
            id: breakdownDetails
            objectName: "envelopeBreakdown"
            width: parent.width
            visible: root.expanded && root.currentPlan !== null
            spacing: 4

            Repeater {
                model: root.currentPlan ? root.currentPlan.guidanceRows : []

                delegate: Text {
                    id: guidanceItem
                    required property string modelData
                    text: guidanceItem.modelData
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.ink
                }
            }
        }

        // Per-Currency Cash Activity Plan & Post-Port Cash Reconciliation
        Rectangle {
            objectName: "cashReconciliationBox"
            width: parent.width
            visible: root.currentPlan !== null
            implicitHeight: reconCol.implicitHeight + 20
            radius: 6
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Column {
                id: reconCol
                anchors {
                    left: parent.left
                    right: parent.right
                    top: parent.top
                    margins: 10
                }
                spacing: 8

                Text {
                    width: parent.width
                    text: root.activityText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.ink
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Rectangle {
                        width: reconCol.width - setActBtn.width - 8
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: Skin.card
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: plannedActivityInput.text.length === 0
                            text: Money.activityCashLabel
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            color: Skin.muted
                        }

                        TextInput {
                            id: plannedActivityInput
                            objectName: "plannedActivityInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            inputMethodHints: Qt.ImhFormattedNumbersOnly
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            color: Skin.ink
                        }
                    }

                    Rectangle {
                        id: setActBtn
                        objectName: "setPlannedActivityBtn"
                        width: Math.max(54, setActText.implicitWidth + 20)
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: Skin.tabChoiceOn
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: setActText
                            anchors.centerIn: parent
                            text: Money.applyLabel
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.bold: true
                            color: Skin.tabChoiceOnText
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.applyActivityCash()
                        }
                    }
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Rectangle {
                        width: reconCol.width - logCashBtn.width - 8
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: Skin.card
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: cashSpentInput.text.length === 0
                            text: Money.cashSpentLabel
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            color: Skin.muted
                        }

                        TextInput {
                            id: cashSpentInput
                            objectName: "cashSpentInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            inputMethodHints: Qt.ImhFormattedNumbersOnly
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            color: Skin.ink
                        }
                    }

                    Rectangle {
                        id: logCashBtn
                        objectName: "recordCashSpentBtn"
                        width: Math.max(54, logCashText.implicitWidth + 20)
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: Skin.actionButtonOn
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: logCashText
                            anchors.centerIn: parent
                            text: Money.recordLabel
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.bold: true
                            color: Skin.actionButtonOnText
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.logCashSpent()
                        }
                    }
                }

                Text {
                    objectName: "cashRemainingLabel"
                    width: parent.width
                    text: root.reconciliationText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.bold: true
                    color: Skin.navy
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
}
