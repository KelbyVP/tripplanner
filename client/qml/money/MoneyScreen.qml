pragma ComponentBehavior: Bound
import QtQuick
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

            // Foreign cash order empty plate (tools below remain usable on every trip)
            Rectangle {
                id: emptyPlate
                width: parent.width
                height: Math.max(88, Math.ceil(Theme.sp(72)))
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
                    color: Skin.muted
                }
            }

            ExchangeRateCard {
                width: parent.width
            }

            TipCalculatorCard {
                width: parent.width
            }

            ExpenseLedgerCard {
                width: parent.width
            }

            BudgetBreakEvenCard {
                width: parent.width
            }
        }
    }
}
