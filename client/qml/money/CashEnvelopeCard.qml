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

    readonly property string targetText: currentPlan ? currentPlan.targetLine : ""
    readonly property string dayCountText: currentPlan ? currentPlan.dayCountLine : ""
    readonly property string portSummary: currentPlan ? currentPlan.portLine : ""

    Column {
        id: mainCol
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        spacing: 12

        // Currency rail selector
        Row {
            spacing: 8
            Repeater {
                model: Money.currencyPlans
                delegate: Rectangle {
                    id: tabBtn
                    required property int index
                    required property var modelData
                    width: 60
                    height: 28
                    radius: 4
                    color: root.currentIndex === tabBtn.index ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: tabBtn.modelData.currencyCode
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

        // Explanation line when a chip is tapped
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
                    width: splitBarContainer.width * (root.currentPlan ? root.currentPlan.toursShare : 0)
                    height: parent.height
                    color: Skin.ink
                }
                Rectangle {
                    width: splitBarContainer.width * (root.currentPlan ? root.currentPlan.taxisShare : 0)
                    height: parent.height
                    color: Skin.navy
                }
                Rectangle {
                    width: splitBarContainer.width * (root.currentPlan ? root.currentPlan.tipsShare : 0)
                    height: parent.height
                    color: Skin.rule
                }
                Rectangle {
                    width: splitBarContainer.width * (root.currentPlan ? root.currentPlan.reserveShare : 0)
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
            visible: root.expanded && root.currentPlan
            spacing: 4

            Repeater {
                model: root.currentPlan ? root.currentPlan.guidanceRows : []

                delegate: Text {
                    required property string modelData
                    text: modelData
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.ink
                }
            }
        }
    }
}
