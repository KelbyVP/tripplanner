pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Money

Item {
    id: root

    readonly property bool showingEmpty: !Money.hasForeignCashNeeds
    readonly property string emptyLine: Money.emptyLine

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: mainCol.implicitHeight + 32
        clip: true

        Column {
            id: mainCol
            width: Math.min(parent.width - 32, 600)
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 16
            spacing: 16

            CashEnvelopeCard {
                width: parent.width
                visible: !root.showingEmpty
            }

            ExchangeRateCard {
                width: parent.width
                visible: !root.showingEmpty
            }

            TipCalculatorCard {
                width: parent.width
                visible: !root.showingEmpty
            }

            // Empty plate fallback
            Rectangle {
                id: emptyPlate
                width: parent.width
                height: 120
                radius: 8
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                visible: root.showingEmpty

                Text {
                    anchors.centerIn: parent
                    text: root.emptyLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    color: Skin.inkMuted
                }
            }
        }
    }
}
