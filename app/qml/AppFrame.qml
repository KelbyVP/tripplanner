pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Today
import TripPlanner.LeaveBy
import TripPlanner.Ports
import TripPlanner.Pack
import TripPlanner.Memories
import TripPlanner.Screening
import TripPlanner.Skin

// The phone shell: one tab stack over one bottom nav. Leave-by is a stack
// push from Today, not a tab.
Item {
    id: frame

    property string initialPage: "today"
    property string destination: Destinations.has(frame.initialPage)
                                 ? frame.initialPage : "today"
    property bool leaveByOpen: frame.initialPage === "leaveby"
    property bool captureOpen: frame.initialPage === "capture"
    // Brief 19 PR 5. The gallery is a page, not a tab: a traveler reaches it by
    // promoting a set, never by browsing to it. PR 6 opens it from
    // `Share this day with the trip` once a model makes that control live; until
    // then `--page screening` is the only way in, which is deliberate.
    property bool screeningOpen: frame.initialPage === "screening"

    // Brief 16 K6. Today.create() must run before Ports.refresh(), including
    // --page ports, so the one repository is already configured.
    readonly property var todayOwner: Today
    readonly property var packOwner: Pack
    readonly property var memoriesOwner: Memories

    readonly property bool onPhone: Theme.phoneChrome
    readonly property bool onDarkPage: frame.leaveByOpen

    Rectangle {
        anchors.fill: parent
        color: frame.onPhone ? Skin.kraft : Skin.navy
    }

    Item {
        id: phone
        width: frame.onPhone ? parent.width : Math.min(Theme.phoneWidth, parent.width - 24)
        height: frame.onPhone ? parent.height : Math.min(parent.height - 24, 852)
        anchors.centerIn: parent

        Rectangle {
            anchors.fill: parent
            radius: frame.onPhone ? 0 : 28
            color: frame.onDarkPage ? Skin.navy : Skin.kraft
            clip: true
            border.color: frame.onPhone ? "transparent" : Skin.ink
            border.width: frame.onPhone ? 0 : 1

            Loader {
                anchors.fill: parent
                z: 2
                active: Capture.cameraOpen
                sourceComponent: cameraViewPage
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    StackLayout {
                        id: pages
                        anchors.fill: parent
                        currentIndex: Destinations.indexOf(frame.destination)

                        Repeater {
                            model: Destinations.tabs

                            delegate: Loader {
                                id: pageLoader
                                required property int index
                                required property var modelData

                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                readonly property bool current: pageLoader.index === pages.currentIndex
                                property bool everVisited: false
                                onCurrentChanged: {
                                    if (pageLoader.current)
                                        pageLoader.everVisited = true
                                    if (pageLoader.current && pageLoader.modelData.page === "ports")
                                        Ports.refresh()
                                    if (pageLoader.current && pageLoader.modelData.page === "pack")
                                        Pack.refresh()
                                    if (pageLoader.current && pageLoader.modelData.page === "memories")
                                        Memories.refresh()
                                }
                                active: pageLoader.current || pageLoader.everVisited

                                sourceComponent: pageLoader.modelData.page === "today" ? todayPage
                                                 : pageLoader.modelData.page === "ports" ? portsPage
                                                 : pageLoader.modelData.page === "pack" ? packPage
                                                 : pageLoader.modelData.page === "memories" ? memoriesPage
                                                 : stubPage

                                Component {
                                    id: stubPage
                                    StubScreen {
                                        title: pageLoader.modelData.label
                                        line: pageLoader.modelData.stubLine
                                    }
                                }
                            }
                        }
                    }

                    Loader {
                        anchors.fill: parent
                        active: frame.leaveByOpen
                        sourceComponent: leaveByPage
                    }

                    Loader {
                        anchors.fill: parent
                        active: frame.captureOpen
                        sourceComponent: capturePage
                    }

                    Loader {
                        anchors.fill: parent
                        active: frame.screeningOpen
                        sourceComponent: screeningPage
                    }
                }

                JillBottomNav {
                    objectName: "bottomNav"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 64
                    activeTab: frame.destination
                    dark: frame.onDarkPage
                    onTabClicked: function(tab) {
                        frame.destination = tab
                        frame.leaveByOpen = false
                        frame.captureOpen = false
                    }
                }
            }
        }
    }

    Component {
        id: todayPage
        Item {
            TodayScreen {
                anchors.fill: parent
                hasLeaveBy: LeaveBy.hasLeaveBy
                leaveByLabel: LeaveBy.leaveByLabel
                leaveBy: LeaveBy.leaveBy
                onLeaveByRequested: frame.leaveByOpen = true
            }
            ReviewBanner {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
            }
        }
    }

    Component {
        id: portsPage
        PortsScreen {}
    }

    Component {
        id: packPage
        PackScreen {}
    }

    Component {
        id: memoriesPage
        Item {
            MemoriesScreen {
                anchors.fill: parent
            }
            MemoryDetail {
                anchors.fill: parent
            }
            PersonSearch {
                anchors.fill: parent
                visible: false
            }
            ReviewTray {
                anchors.fill: parent
                visible: Memories.trayOpen
            }
        }
    }

    Component {
        id: leaveByPage
        LeaveByScreen {
            onBackRequested: frame.leaveByOpen = false
        }
    }

    Component {
        id: capturePage
        CaptureScreen {
            onBackRequested: frame.captureOpen = false
        }
    }

    Component {
        id: screeningPage
        ScreeningScreen {
            // K11. The screen runs on open, over the set being promoted, and
            // never on the capture path.
            Component.onCompleted: Screening.screenAll()
        }
    }

    Component {
        id: cameraViewPage
        CameraView {}
    }

    Connections {
        target: Ports
        function onRowActivated(date) {
            frame.destination = "today"
            Today.selectDate(date)
        }
    }
}
