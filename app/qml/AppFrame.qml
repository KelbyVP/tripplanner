pragma ComponentBehavior: Bound
import QtQml
import QtQuick
import QtQuick.Layouts
import TripPlanner.Today
import TripPlanner.LeaveBy
import TripPlanner.Skin
import TripPlanner.Update

// The phone shell: one tab stack over one bottom nav. Leave-by is a stack
// push from Today, not a tab.
Item {
    id: frame

    property string initialPage: "today"
    // The tab the stack rests on: the page itself when it is a tab, the tab an
    // overlay sits over, and "" for an id the catalogue does not know. It read
    // as Today for anything unknown, so a mistyped page painted a real screen.
    // main.cpp refuses an unknown --page before this binding runs.
    // NavigationState owns the tab, the overlay stack, and the sheet. These
    // properties are the names the screens already bind.
    readonly property bool navSeeded: NavigationState.seed(initialPage)
    onInitialPageChanged: NavigationState.seed(initialPage)
    readonly property string destination: NavigationState.tab
    onDestinationChanged: {
        if (destination !== "")
            Destinations.setLastDestination(destination)
        // Step 2: leaving Memories stops a live take. The Stop control's
        // take must not keep recording in the background once the traveler is
        // on another surface. `state === "recording"` guards every other exit,
        // so a tab tap or a nav action away from Memories finalizes only a
        // live voice take and is a no-op otherwise.
        if (destination !== "memories")
            frame.stopLiveTake()
    }
    // Step 2: the same guarded stop for "leaving the app" is wired in
    // main.cpp on aboutToQuit. The on-screen Stop is the third exit.
    function stopLiveTake() {
        if (Capture.state === "recording")
            Capture.stopVoice()
    }
    // Step 3: the camera's last-shot thumbnail asks the shell to open that
    // picture. The viewfinder covers Memories, so we remember which still was
    // tapped, close the camera, and let the memories page open that detail.
    property string pendingStillOpen: ""
    function openStillFromCamera() {
        frame.pendingStillOpen = Capture.lastStillUrl
        Capture.closeCamera()
    }
    // Step 4: a take that just saved becomes the landing target, so closing the
    // viewfinder (Close or back) lands on that picture in the library at the
    // top of its day instead of clearing the selection. The still-save is what
    // makes it a "take"; without one the close still clears.
    function rememberStill() {
        frame.pendingStillOpen = Capture.lastStillUrl
    }
    readonly property bool leaveByOpen: NavigationState.leaveByOpen
    readonly property bool captureOpen: NavigationState.captureOpen
    // Brief 19 PR 5/PR 6. The gallery is a page, not a tab: a traveler reaches
    // it by promoting a set, never by browsing to it. `Share this day with the
    // trip` opens it on one day; `--page screening` still reaches it with no day
    // named and stays the developer route.
    readonly property bool screeningOpen: NavigationState.screeningOpen
    readonly property bool readinessOpen: NavigationState.readinessOpen
    // Brief 20 K1, K2. In Town overlay over Ports.
    readonly property bool inTownOpen: NavigationState.inTownOpen
    // The §2.7 skin-category map's settings screen, an overlay over Today.
    readonly property bool settingsOpen: NavigationState.settingsOpen
    // The day being promoted, or "" for the whole set. It decides which of the
    // two screening calls the page makes, so it is set BEFORE the loader runs.
    readonly property string screeningDay: NavigationState.screeningDay
    readonly property string sheet: NavigationState.sheet

    function selectTab(tab) {
        NavigationState.setTab(tab)
    }

    // A tab tap or a nav chord. The gallery loader is dropped here because
    // that destruction is what clears the verdicts.
    function presentTab(tab) {
        NavigationState.presentTab(tab)
        screeningLoader.source = ""
    }

    // Back on a screen closes that screen. When it is the top of the stack
    // and no sheet is up, that is NavigationState.back().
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

    function closeInTown() {
        frame.dismiss("intown")
    }

    // Brief 19 PR 6. The one way the gallery is opened from inside the app.
    // Memories asks; the shell decides where the page goes.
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
        // K10. Dropping the loader destroys the gallery, and that destruction
        // clears the verdicts. An ordinary tab tap never builds the model.
        NavigationState.closeOverlay("screening")
        screeningLoader.source = ""
    }

    // Brief 16 K6. Today.create() must run before Ports.refresh(), including
    // --page ports, so the one repository is already configured.
    readonly property var todayOwner: Today

    // TDD 01 6.4.4 / gap S20. Structure resolves from the viewport width, not
    // from the operating system. The frame is the one reporter of that width.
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

    // TDD 01 6.4.5, gap S29. The shortcut set is built from the action table,
    // not written out here, and only the enabled rows get a chord - so a device
    // with no keyboard creates none at all. Instantiator rather than Repeater
    // because a Shortcut is not an Item.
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
        width: frame.onPhone ? parent.width : Math.min(Theme.phoneWidth, parent.width - 24)
        height: frame.onPhone ? parent.height : Math.min(parent.height - 24, 852)
        anchors.centerIn: parent

        Rectangle {
            anchors.fill: parent
            radius: frame.onPhone ? 0 : 28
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

            // TP-13. After onboarding: empty plate, or select/create sheets.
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

            // Above onboarding (10) and update (20): a live viewfinder must
            // never paint under a cover (v2 §2.1 / §4).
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

            // Loaded only while a pulled row is contested. The path is the
            // sheet file; the words it paints stay in that file.
            Loader {
                id: contestedLoader
                anchors.fill: parent
                z: 16
                active: Contested.hasContest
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

                // app-spec 4.2 / TDD 01 6.4.13. The frame is drawn once, here,
                // over every page. Screens keep their own heads for now: those
                // belong to the briefs that drew them, and deleting one is that
                // brief's step, not this one.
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
                    Layout.preferredHeight: 64
                    activeTab: frame.destination
                    dark: frame.onDarkPage
                    onTabClicked: function(tab) {
                        frame.presentTab(tab)
                        // A pending library scan stays on the Today banner.
                        // Opening the review tray on every return covered the
                        // photos with "Cannot tell" rows.
                        // MemoriesHost closes its tray when destination leaves the tab.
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

    // Brief 19 PR 6, K4. `Share this day with the trip` is live only while the
    // classifier is ready, and the ViewModel refuses the call otherwise, so this
    // handler runs only for a day the app is actually able to screen.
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
