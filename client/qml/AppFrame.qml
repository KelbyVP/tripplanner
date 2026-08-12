import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner

Item {
    id: frame

    // today | leaveby | ports | pack | memories
    property string currentDestination: "today"
    property string activeTab: "today"

    Rectangle {
        anchors.fill: parent
        color: Theme.jillDesktopWash
    }

    // Phone-width column centered on desktop (Jill mockups ~390–420)
    Item {
        id: phone
        width: Math.min(Theme.phoneWidth, parent.width - 24)
        height: Math.min(parent.height - 24, 780)
        anchors.centerIn: parent

        Rectangle {
            anchors.fill: parent
            radius: 28
            color: frame.currentDestination === "leaveby" ? Theme.jillNavy : Theme.jillGround
            clip: true
            border.color: "#2a3a48"
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                StackView {
                    id: stack
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    initialItem: todayPage
                    Component.onCompleted: {
                        if (typeof initialPage !== "undefined" && initialPage === "leaveby") {
                            frame.currentDestination = "leaveby"
                            frame.activeTab = "ports"
                            stack.push(leaveByPage)
                        }
                    }
                }

                JillBottomNav {
                    id: bottomNav
                    Layout.fillWidth: true
                    Layout.preferredHeight: 58
                    activeTab: frame.activeTab
                    dark: frame.currentDestination === "leaveby"
                    onTabClicked: function(tab) {
                        if (tab === "today") {
                            frame.activeTab = "today"
                            frame.currentDestination = "today"
                            stack.pop(null)
                            if (stack.depth === 0)
                                stack.push(todayPage)
                        } else if (tab === "ports") {
                            // Leave-by is the Ports deep screen for this look-lock
                            frame.activeTab = "ports"
                            frame.currentDestination = "leaveby"
                            if (stack.currentItem && stack.currentItem.objectName === "leaveByScreen")
                                return
                            stack.pop(null)
                            if (stack.depth === 0)
                                stack.push(todayPage)
                            stack.push(leaveByPage)
                        } else {
                            frame.activeTab = tab
                            frame.currentDestination = tab
                            stack.pop(null)
                            if (stack.depth === 0)
                                stack.push(todayPage)
                            stack.push(stubPage, { stubId: tab })
                        }
                    }
                }
            }
        }
    }

    Component {
        id: todayPage
        TodayScreen {
            onRequestLeaveBy: {
                frame.activeTab = "ports"
                frame.currentDestination = "leaveby"
                stack.push(leaveByPage)
            }
        }
    }

    Component {
        id: leaveByPage
        LeaveByScreen {
            objectName: "leaveByScreen"
            onBackRequested: {
                frame.activeTab = "today"
                frame.currentDestination = "today"
                stack.pop()
            }
        }
    }

    Component {
        id: stubPage
        StubScreen { }
    }

    Connections {
        target: todayVm
        function onOpenLeaveByRequested() {
            frame.activeTab = "ports"
            frame.currentDestination = "leaveby"
            stack.push(leaveByPage)
        }
    }
}
