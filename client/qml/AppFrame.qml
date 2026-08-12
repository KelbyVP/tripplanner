import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner

Item {
    id: frame

    property string currentDestination: "today"

    Rectangle {
        anchors.fill: parent
        color: Theme.ground
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            color: Theme.ground
            border.color: Theme.ornament ? Theme.groundRule : "transparent"
            border.width: Theme.ornament ? Theme.hairline : 0

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12

                Text {
                    text: todayVm.tripLabel
                    color: Theme.textPrimary
                    font.family: Theme.titleFont()
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                }

                Item { Layout.fillWidth: true }

                SyncChip {
                    pendingCount: todayVm.offlinePending
                }

                InboxBell {
                    unread: todayVm.unreadCount
                }

                ScopeChip {
                    label: todayVm.scopeLabel
                    accent: todayVm.scopeAccent
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                Layout.preferredWidth: 168
                Layout.fillHeight: true
                color: Theme.groundCard
                border.color: Theme.ornament ? Theme.groundRule : "transparent"
                border.width: Theme.ornament ? 1 : 0

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    Text {
                        text: "Today"
                        color: Theme.textPrimary
                        font.family: Theme.fontSans
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        Layout.preferredHeight: Theme.targetMin
                        verticalAlignment: Text.AlignVCenter
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                frame.currentDestination = "today"
                                stack.pop(null)
                                if (stack.depth === 0)
                                    stack.push(todayPage)
                            }
                        }
                    }

                    DisabledDestination { Layout.fillWidth: true; Layout.preferredHeight: Theme.targetMin; label: "Plan"; pointer: "Plan · A03" }
                    DisabledDestination { Layout.fillWidth: true; Layout.preferredHeight: Theme.targetMin; label: "Prepare"; pointer: "Prepare · A02" }
                    DisabledDestination { Layout.fillWidth: true; Layout.preferredHeight: Theme.targetMin; label: "Money"; pointer: "Money · A04" }
                    DisabledDestination { Layout.fillWidth: true; Layout.preferredHeight: Theme.targetMin; label: "Memories"; pointer: "Memories · A09" }

                    Item { Layout.fillHeight: true }

                    Text {
                        text: todayVm.fixtureBanner
                        color: Theme.textSecondary
                        font.family: Theme.fontSans
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }

            StackView {
                id: stack
                Layout.fillWidth: true
                Layout.fillHeight: true
                initialItem: todayPage
                Component.onCompleted: {
                    if (typeof initialPage !== "undefined" && initialPage === "leaveby")
                        stack.push(leaveByPage)
                }
            }
        }
    }

    Component {
        id: todayPage
        TodayScreen {
            onRequestLeaveBy: stack.push(leaveByPage)
        }
    }

    Component {
        id: leaveByPage
        LeaveByScreen {
            onBackRequested: stack.pop()
        }
    }

    Connections {
        target: todayVm
        function onOpenLeaveByRequested() { stack.push(leaveByPage) }
    }
}
