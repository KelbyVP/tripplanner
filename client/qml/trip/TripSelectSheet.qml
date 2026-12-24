pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin

// TP-13. Select, edit, delete, or create a trip. Always reachable from the trip line.
Rectangle {
    id: root
    objectName: "tripSelectSheet"
    color: Skin.frameGround
    focus: true
    Keys.onEscapePressed: TripGate.closeSheets()

    MouseArea {
        anchors.fill: parent
        onClicked: TripGate.closeSheets()
    }

    Rectangle {
        id: sheet
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Math.min(parent.height * 0.76, listColumn.implicitHeight + Theme.sp(48))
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
                    id: tripRow
                    required property string tripId
                    required property string name
                    required property string kindLabel
                    required property string dateSpan
                    width: ListView.view.width
                    height: Math.max(Theme.sp(56), tripTextCol.implicitHeight + Theme.sp(16))
                    color: tripId === TripGate.activeTripId ? Skin.captureButton : Skin.shellEdgePhone
                    radius: 4

                    ColumnLayout {
                        id: tripTextCol
                        anchors.left: parent.left
                        anchors.right: rowActions.left
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: Theme.sp(8)
                        spacing: 2
                        Text {
                            Layout.fillWidth: true
                            text: tripRow.name
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(15)
                            color: Skin.ink
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: tripRow.kindLabel
                                  + (tripRow.dateSpan.length ? " · " + tripRow.dateSpan : "")
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            color: Skin.muted
                            elide: Text.ElideRight
                        }
                    }

                    MouseArea {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.right: rowActions.left
                        onClicked: TripGate.selectTrip(tripRow.tripId)
                    }

                    Row {
                        id: rowActions
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.sp(8)
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.sp(8)
                        z: 2

                        Rectangle {
                            objectName: "tripSelectEdit"
                            width: editText.implicitWidth + 16
                            height: Math.max(32, Math.ceil(Theme.sp(28)))
                            radius: 4
                            color: Skin.card
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: editText
                                anchors.centerIn: parent
                                text: TripGate.editLabel
                                color: Skin.navy
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: TripGate.openEdit(tripRow.tripId)
                            }
                        }

                        Rectangle {
                            objectName: "tripSelectDelete"
                            width: deleteText.implicitWidth + 16
                            height: Math.max(32, Math.ceil(Theme.sp(28)))
                            radius: 4
                            color: Skin.card
                            border.color: Skin.penRed
                            border.width: 1

                            Text {
                                id: deleteText
                                anchors.centerIn: parent
                                text: TripGate.deleteLabel
                                color: Skin.penRed
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: TripGate.deleteTrip(tripRow.tripId)
                            }
                        }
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
