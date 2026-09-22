pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin

// TP-13. Select another trip or create. Always reachable from the trip line.
Rectangle {
    id: root
    objectName: "tripSelectSheet"
    color: Skin.frameGround

    MouseArea {
        anchors.fill: parent
        onClicked: TripGate.closeSheets()
    }

    Rectangle {
        id: sheet
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Math.min(parent.height * 0.72, listColumn.implicitHeight + Theme.sp(48))
        color: Skin.kraft
        radius: 12

        MouseArea {
            anchors.fill: parent
        }

        ColumnLayout {
            id: listColumn
            anchors.fill: parent
            anchors.margins: Theme.pageInset
            spacing: Theme.sp(12)

            Text {
                text: TripGate.selectTitle
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(22)
                color: Skin.ink
                Layout.fillWidth: true
            }

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: TripGate.trips
                spacing: Theme.sp(8)
                delegate: Rectangle {
                    required property string tripId
                    required property string name
                    required property string kindLabel
                    required property string dateSpan
                    width: ListView.view.width
                    height: Theme.sp(56)
                    color: tripId === TripGate.activeTripId ? Skin.captureButton : Skin.shellEdgePhone
                    radius: 4

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.sp(8)
                        spacing: 2
                        Text {
                            text: name
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(15)
                            color: Skin.ink
                        }
                        Text {
                            text: kindLabel + (dateSpan.length ? " · " + dateSpan : "")
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            color: Skin.muted
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: TripGate.selectTrip(tripId)
                    }
                }
            }

            Rectangle {
                objectName: "tripSelectCreate"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.sp(44)
                radius: 4
                color: Skin.navy

                Text {
                    anchors.centerIn: parent
                    text: TripGate.createLabel
                    color: Skin.kraft
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(15)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: TripGate.openCreate()
                }
            }
        }
    }
}
