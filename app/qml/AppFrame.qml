pragma ComponentBehavior: Bound
import QtQml
import QtQuick
import QtQuick.Layouts
import TripPlanner.Today
import TripPlanner.LeaveBy
import TripPlanner.InTown
import TripPlanner.Skin
import TripPlanner.Update

// The responsive shell: one tab stack over one nav bar, adapting cleanly across
// compact, medium, and expanded viewports without clamping desktop windows into
// a 400x852 phone bezel. Leave-by is a stack push from Today, not a tab.
Item {
    id: frame

    property string initialPage: "today"
    readonly property bool navSeeded: NavigationState.seed(initialPage)
    onInitialPageChanged: NavigationState.seed(initialPage)
    readonly property string destination: NavigationState.tab
    onDestinationChanged: {
        if (destination !== "")
            Destinations.setLastDestination(destination)
        if (destination !== "memories")
            frame.stopLiveTake()
    }
    function stopLiveTake() {
        if (Capture.state === "recording")
            Capture.stopVoice()
    }
    property string pendingStillOpen: ""
    function openStillFromCamera() {
        frame.pendingStillOpen = Capture.lastStillUrl
        Capture.closeCamera()
    }
    function rememberStill() {
        frame.pendingStillOpen = Capture.lastStillUrl
    }
    readonly property bool leaveByOpen: NavigationState.leaveByOpen
    readonly property bool captureOpen: NavigationState.captureOpen
    readonly property bool screeningOpen: NavigationState.screeningOpen
    readonly property bool readinessOpen: NavigationState.readinessOpen
    readonly property bool inTownOpen: NavigationState.inTownOpen
    readonly property bool settingsOpen: NavigationState.settingsOpen
    readonly property string screeningDay: NavigationState.screeningDay
    readonly property string sheet: NavigationState.sheet

    function selectTab(tab) {
        NavigationState.setTab(tab)
    }

    function presentTab(tab) {
        NavigationState.presentTab(tab)
        screeningLoader.source = ""
    }

    function dismiss(id) {
        var top = NavigationState.top()
        if (sheet.length === 0 && top === id)
            NavigationState.back()
        else
            NavigationState.closeOverlay(id)
        if (id === "screening")
            screeningLoader.source = ""
    }

    function openInTown() {
        NavigationState.setTab(Destinations.tabUnder("intown"))
        NavigationState.closeOverlay("leaveby")
        NavigationState.closeOverlay("capture")
        frame.closeScreening()
        NavigationState.openOverlay("intown")
    }

    function openInTownForPlace(portName, country, allAboardMin, gangwayOpenMin) {
        var mins = (allAboardMin > gangwayOpenMin && gangwayOpenMin >= 0)
                   ? (allAboardMin - gangwayOpenMin)
                   : 0
        if (mins >= 60) {
            var hrs = mins / 60
            InTown.setAshore((mins % 60 === 0) ? hrs.toFixed(0) : hrs.toFixed(1), "hr")
        } else if (mins > 0) {
            InTown.setAshore("" + mins, "min")
        } else {
            InTown.setAshore("", "")
        }
        InTown.openPlace(portName, country, allAboardMin, gangwayOpenMin)
        frame.openInTown()
    }

    function closeInTown() {
        frame.dismiss("intown")
    }

    function openScreening(dayDate) {
        NavigationState.setScreeningDay(dayDate)
        NavigationState.setTab(Destinations.tabUnder("screening"))
        NavigationState.closeOverlay("leaveby")
        NavigationState.closeOverlay("capture")
        NavigationState.openOverlay("screening")
        frame.armScreening()
    }

    function armScreening() {
        if (!frame.screeningOpen || screeningLoader.item)
            return
        screeningLoader.setSource("qrc:/qt/qml/TripPlanner/Screening/qml/ScreeningHost.qml",
                                  { "day": frame.screeningDay })
    }

    function closeScreening() {
        NavigationState.closeOverlay("screening")
        screeningLoader.source = ""
    }

    readonly property var todayOwner: Today

    readonly property bool onPhone: Viewport.compact
    readonly property bool onDarkPage: frame.leaveByOpen

    onWidthChanged: Viewport.setViewport(frame.width, frame.height)
    onHeightChanged: Viewport.setViewport(frame.width, frame.height)
    Component.onCompleted: {
        Viewport.setViewport(frame.width, frame.height)
        Update.checkForUpdate()
        Today.restoreLastDate()
        if (Onboarding.isOnboarded)
            TripGate.applyLastOpen()
        Chrome.setTripCount(TripGate.tripCount)
        frame.armScreening()
    }

    readonly property int shortcutCount: shortcuts.count

    Instantiator {
        id: shortcuts
        model: Actions.enabledActions
        delegate: Shortcut {
            required property var modelData
            sequence: modelData.sequence
            onActivated: Actions.trigger(modelData.id)
        }
    }

    Shortcut {
        sequence: "Escape"
        enabled: Platform.hasKeyboard
        onActivated: {
            if (Contested.sheetVisible) {
                Contested.dismiss()
            } else if (TripGate.aboutOpen) {
                TripGate.closeAbout()
            } else if (TripGate.createOpen) {
                TripGate.closeCreate()
            } else if (TripGate.selectOpen) {
                TripGate.closeSelect()
            } else if (frame.settingsOpen) {
                frame.dismiss("settings")
            } else if (frame.inTownOpen) {
                frame.closeInTown()
            } else if (frame.screeningOpen) {
                frame.dismiss("screening")
            } else if (frame.captureOpen) {
                frame.dismiss("capture")
            } else if (frame.leaveByOpen) {
                frame.dismiss("leaveby")
            }
        }
    }

    Connections {
        target: Actions
        function onActivated(id) {
            if (id === "skin.cycle") {
                Skin.cycle()
                return
            }
            var tab = Destinations.tabForDestination(Actions.destinationFor(id))
            if (tab === "")
                return
            frame.presentTab(tab)
        }
    }

    Rectangle {
        anchors.fill: parent
        color: frame.onPhone ? Skin.shellSurroundPhone : Skin.shellSurround
    }

    Item {
        id: phone
        anchors.fill: parent
        anchors.margins: frame.onPhone ? 0 : 12

        Rectangle {
            anchors.fill: parent
            radius: frame.onPhone ? 0 : 16
            color: frame.onDarkPage ? Skin.frameGroundDark : Skin.frameGround
            clip: true
            border.color: frame.onPhone ? Skin.shellEdgePhone : Skin.shellEdge
            border.width: frame.onPhone ? 0 : 1

            Loader {
                anchors.fill: parent
                z: 10
                active: !Onboarding.isOnboarded
                source: !Onboarding.isOnboarded
                        ? "qrc:/qt/qml/TripPlanner/Overlays/qml/onboarding/OnboardingOverlay.qml"
                        : ""
            }

            Loader {
                anchors.fill: parent
                z: 11
                active: Onboarding.isOnboarded && TripGate.needsEmptyPlate
                source: (Onboarding.isOnboarded && TripGate.needsEmptyPlate)
                        ? "qrc:/qt/qml/TripPlanner/Overlays/qml/trip/TripEmptyPlate.qml"
                        : ""
            }

            Loader {
                anchors.fill: parent
                z: 12
                active: Onboarding.isOnboarded && TripGate.selectOpen
                source: (Onboarding.isOnboarded && TripGate.selectOpen)
                        ? "qrc:/qt/qml/TripPlanner/Overlays/qml/trip/TripSelectSheet.qml"
                        : ""
            }

            Loader {
                anchors.fill: parent
                z: 13
                active: Onboarding.isOnboarded && TripGate.createOpen
                source: (Onboarding.isOnboarded && TripGate.createOpen)
                        ? "qrc:/qt/qml/TripPlanner/Overlays/qml/trip/TripCreateSheet.qml"
                        : ""
            }

            Loader {
                anchors.fill: parent
                z: 14
                active: Onboarding.isOnboarded && TripGate.aboutOpen
                source: (Onboarding.isOnboarded && TripGate.aboutOpen)
                        ? "qrc:/qt/qml/TripPlanner/Overlays/qml/trip/AboutSheet.qml"
                        : ""
            }

            Loader {
                anchors.fill: parent
                z: 20
                active: Update.hasUpdate
                source: Update.hasUpdate
                        ? "qrc:/qt/qml/TripPlanner/Overlays/qml/update/UpdateDialog.qml"
                        : ""
            }

            Loader {
                anchors.fill: parent
                z: 25
                active: Capture.cameraOpen
                source: "qrc:/qt/qml/TripPlanner/Capture/CameraView.qml"
                onLoaded: {
                    if (item)
                        item.lastStillActivated.connect(frame.openStillFromCamera)
                }
            }

            Loader {
                id: contestedLoader
                anchors.fill: parent
                z: 16
                active: Contested.sheetVisible
                onActiveChanged: contestedLoader.openContested()
                Component.onCompleted: contestedLoader.openContested()
                function openContested() {
                    if (!contestedLoader.active) {
                        contestedLoader.source = ""
                        return
                    }
                    contestedLoader.setSource(
                                "qrc:/qt/qml/TripPlanner/Overlays/qml/conflict/ContestedFieldSheet.qml",
                                { "model": Contested })
                }
                onLoaded: {
                    if (item)
                        item.open()
                }
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                PersistentFrame {
                    Layout.fillWidth: true
                    dark: frame.onDarkPage
                }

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
                                    pageLoader.openPage()
                                }
                                active: pageLoader.current || pageLoader.everVisited
                                onActiveChanged: pageLoader.openPage()
                                Component.onCompleted: pageLoader.openPage()

                                function openPage() {
                                    if (!pageLoader.active || pageLoader.item)
                                        return
                                    var page = pageLoader.modelData.page
                                    if (page === "today") {
                                        pageLoader.sourceComponent = todayPage
                                    } else if (page === "ports") {
                                        pageLoader.setSource("qrc:/qt/qml/TripPlanner/Plan/qml/PortsTab.qml",
                                                             { "shell": frame })
                                        if (pageLoader.item)
                                            pageLoader.item.dateChosen.connect(function (date) {
                                                Today.selectDate(date)
                                            })
                                    } else if (page === "pack") {
                                        pageLoader.setSource("qrc:/qt/qml/TripPlanner/Pack/qml/prepare/PackTab.qml",
                                                             { "activeSubTab": frame.initialPage === "readiness" ? "readiness" : "pack" })
                                    } else if (page === "money") {
                                        pageLoader.setSource("qrc:/qt/qml/TripPlanner/Money/qml/money/MoneyTab.qml")
                                    } else if (page === "memories") {
                                        pageLoader.setSource("qrc:/qt/qml/TripPlanner/qml/MemoriesHost.qml")
                                        if (pageLoader.item)
                                            pageLoader.item.shell = frame
                                    }
                                    if (pageLoader.current && pageLoader.item && pageLoader.item.refresh)
                                        pageLoader.item.refresh()
                                }
                            }
                        }
                    }

                    Loader {
                        id: leaveByLoader
                        anchors.fill: parent
                        active: frame.leaveByOpen
                        source: frame.leaveByOpen
                                ? "qrc:/qt/qml/TripPlanner/LeaveByUi/qml/LeaveByScreen.qml"
                                : ""
                    }
                    Connections {
                        target: leaveByLoader.item
                        ignoreUnknownSignals: true
                        function onBackRequested() { frame.dismiss("leaveby") }
                    }

                    Loader {
                        id: captureLoader
                        anchors.fill: parent
                        active: frame.captureOpen
                        source: frame.captureOpen
                                ? "qrc:/qt/qml/TripPlanner/Skin/qml/CaptureScreen.qml"
                                : ""
                    }
                    Connections {
                        target: captureLoader.item
                        ignoreUnknownSignals: true
                        function onBackRequested() { frame.dismiss("capture") }
                    }

                    Loader {
                        id: screeningLoader
                        anchors.fill: parent
                        active: frame.screeningOpen
                        onLoaded: {
                            if (item)
                                item.backRequested.connect(function() { frame.dismiss("screening") })
                        }
                    }

                    Loader {
                        id: inTownLoader
                        anchors.fill: parent
                        active: frame.inTownOpen
                        source: frame.inTownOpen ? "qrc:/qt/qml/TripPlanner/InTown/qml/InTownScreen.qml" : ""
                        onLoaded: {
                            if (item)
                                item.backRequested.connect(function() { frame.closeInTown() })
                        }
                    }

                    Loader {
                        anchors.fill: parent
                        active: frame.settingsOpen
                        sourceComponent: settingsPage
                    }
                }

                BottomNav {
                    objectName: "bottomNav"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(64, Math.ceil(Theme.sp(38)))
                    activeTab: frame.destination
                    dark: frame.onDarkPage
                    onTabClicked: function(tab) {
                        frame.presentTab(tab)
                    }
                }
            }
        }
    }

    Component {
        id: todayPage
        TodayScreen {
            id: todayScreen
            hasLeaveBy: LeaveBy.hasLeaveBy
            leaveByLabel: LeaveBy.leaveByLabel
            leaveBy: LeaveBy.leaveBy
            leaveByMeta: LeaveBy.leaveByMeta
            onLeaveByRequested: NavigationState.openOverlay("leaveby")
            ReviewBanner {
                parent: todayScreen.bannerSlot
                anchors.left: parent.left
                anchors.right: parent.right
                onOpenRequested: {
                    NavigationState.setTab("memories")
                    NavigationState.closeOverlay("leaveby")
                    NavigationState.closeOverlay("capture")
                    frame.closeScreening()
                }
            }
            TravelItemSection {
                dateIso: Today.currentDateIso
                parent: todayScreen.travelSlot
                anchors.left: parent.left
                anchors.right: parent.right
            }
        }
    }

    Component {
        id: settingsPage
        SettingsScreen {
            onBackRequested: frame.dismiss("settings")
        }
    }

    Connections {
        target: Onboarding
        function onIsOnboardedChanged() {
            if (Onboarding.isOnboarded)
                TripGate.applyLastOpen()
        }
    }

    Connections {
        target: TripGate
        function onTripsChanged() {
            Chrome.setTripCount(TripGate.tripCount)
        }
        function onTripActivated(id) {
            Chrome.setTripCount(TripGate.tripCount)
        }
    }
}
