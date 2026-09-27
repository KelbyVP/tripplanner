pragma ComponentBehavior: Bound
import QtQml
import QtQuick
import QtQuick.Layouts
import TripPlanner.Today
import TripPlanner.LeaveBy
import TripPlanner.Ports
import TripPlanner.Plan
import TripPlanner.Pack
import TripPlanner.Memories
import TripPlanner.Screening
import TripPlanner.Money
import TripPlanner.InTown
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
    property string destination: Destinations.tabUnder(frame.initialPage)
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
    property bool leaveByOpen: frame.initialPage === "leaveby"
    property bool captureOpen: frame.initialPage === "capture"
    // Brief 19 PR 5/PR 6. The gallery is a page, not a tab: a traveler reaches
    // it by promoting a set, never by browsing to it. `Share this day with the
    // trip` opens it on one day; `--page screening` still reaches it with no day
    // named and stays the developer route.
    property bool screeningOpen: frame.initialPage === "screening"
    property bool readinessOpen: frame.initialPage === "readiness"
    // Brief 20 K1, K2. In Town overlay over Ports.
    property bool inTownOpen: frame.initialPage === "intown"
    // The day being promoted, or "" for the whole set. It decides which of the
    // two screening calls the page makes, so it is set BEFORE the loader runs.
    property string screeningDay: ""

    function openInTown() {
        frame.destination = Destinations.tabUnder("intown")
        frame.leaveByOpen = false
        frame.captureOpen = false
        frame.closeScreening()
        frame.inTownOpen = true
    }

    function closeInTown() {
        frame.inTownOpen = false
    }

    // Brief 19 PR 6. The one way the gallery is opened from inside the app.
    // Memories asks; the shell decides where the page goes.
    function openScreening(dayDate) {
        frame.screeningDay = dayDate
        frame.destination = Destinations.tabUnder("screening")
        frame.leaveByOpen = false
        frame.captureOpen = false
        frame.screeningOpen = true
    }

    function closeScreening() {
        // K10. The verdicts and the overrides go with the gallery, by every way
        // out of it and not only the one the page owns. The bottom nav and the
        // action table close it too, and while the clearing lived in Back an
        // override taken on one day was still standing the next time the
        // gallery opened. Nothing to close asks the singleton nothing, so an
        // ordinary tab tap does not build a screening model in order to empty
        // it.
        if (frame.screeningOpen)
            Screening.clear()
        frame.screeningOpen = false
        frame.screeningDay = ""
    }

    // Brief 16 K6. Today.create() must run before Ports.refresh(), including
    // --page ports, so the one repository is already configured.
    readonly property var todayOwner: Today
    readonly property var packOwner: Pack
    readonly property var memoriesOwner: Memories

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
            frame.destination = tab
            frame.leaveByOpen = false
            frame.captureOpen = false
            frame.closeScreening()
            frame.closeInTown()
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
                sourceComponent: onboardingOverlayPage
            }

            // TP-13. After onboarding: empty plate, or select/create sheets.
            Loader {
                anchors.fill: parent
                z: 11
                active: Onboarding.isOnboarded && TripGate.needsEmptyPlate
                sourceComponent: tripEmptyPage
            }

            Loader {
                anchors.fill: parent
                z: 12
                active: Onboarding.isOnboarded && TripGate.selectOpen
                sourceComponent: tripSelectPage
            }

            Loader {
                anchors.fill: parent
                z: 13
                active: Onboarding.isOnboarded && TripGate.createOpen
                sourceComponent: tripCreatePage
            }

            Loader {
                anchors.fill: parent
                z: 14
                active: Onboarding.isOnboarded && TripGate.aboutOpen
                sourceComponent: aboutSheetPage
            }

            Loader {
                anchors.fill: parent
                z: 20
                active: Update.hasUpdate
                sourceComponent: updateDialogPage
            }

            // Above onboarding (10) and update (20): a live viewfinder must
            // never paint under a cover (v2 §2.1 / §4).
            Loader {
                anchors.fill: parent
                z: 25
                active: Capture.cameraOpen
                sourceComponent: cameraViewPage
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
                                    if (pageLoader.current && pageLoader.modelData.page === "ports")
                                        Ports.refresh()
                                    if (pageLoader.current && pageLoader.modelData.page === "pack")
                                        Pack.refresh()
                                    if (pageLoader.current && pageLoader.modelData.page === "memories")
                                        Memories.refresh()
                                    if (pageLoader.current && pageLoader.modelData.page === "money")
                                        Money.refresh()
                                }
                                active: pageLoader.current || pageLoader.everVisited

                                sourceComponent: pageLoader.modelData.page === "today" ? todayPage
                                                 : pageLoader.modelData.page === "ports" ? portsPage
                                                 : pageLoader.modelData.page === "pack" ? packPage
                                                 : pageLoader.modelData.page === "money" ? moneyPage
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

                    Loader {
                        anchors.fill: parent
                        active: frame.inTownOpen
                        sourceComponent: inTownPage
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
                        frame.closeScreening()
                        frame.closeInTown()
                        // A pending library scan stays on the Today banner.
                        // Opening the review tray on every return covered the
                        // photos with "Cannot tell" rows.
                        if (tab !== "memories")
                            Memories.closeTray()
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
            onLeaveByRequested: frame.leaveByOpen = true
            ReviewBanner {
                parent: todayScreen.bannerSlot
                anchors.left: parent.left
                anchors.right: parent.right
                onOpenRequested: {
                    frame.destination = "memories"
                    frame.leaveByOpen = false
                    frame.captureOpen = false
                    frame.closeScreening()
                }
            }
            TravelItemSection {
                parent: todayScreen.travelSlot
                anchors.left: parent.left
                anchors.right: parent.right
            }
        }
    }

    Component {
        id: portsPage
        PlanScreen {}
    }

    Component {
        id: packPage
        PrepareScreen {
            activeSubTab: frame.initialPage === "readiness" ? "readiness" : "pack"
        }
    }

    Component {
        id: moneyPage
        MoneyScreen {}
    }

    Component {
        id: memoriesPage
        Item {
            id: memoriesRoot
            // True only after this visit to Memories has shown the camera, so
            // closing it returns to the library instead of a photo that was
            // already open underneath.
            property bool cameraWasOpen: false
            // Step 3: file URL -> memory id for the last-shot thumbnail open.
            property var stillIdByUrl: ({})
            function idForStillUrl(url) {
                var hit = memoriesRoot.stillIdByUrl[url]
                return hit === undefined ? "" : hit
            }
            // TP-21 §5.1: Memories routes take actions into the Capture
            // singleton (Photo / Video / Voice on MemoriesScreen). No second
            // shutter stack under this page.
            MemoriesScreen {
                anchors.fill: parent
            }
            MemoryDetail {
                anchors.fill: parent
            }
            PersonSearch {
                anchors.fill: parent
            }
            ReviewTray {
                anchors.fill: parent
                visible: Memories.trayOpen
            }
            Connections {
                target: Capture
                function onRecentChanged() {
                    Memories.refresh()
                }
                function onStillSaved() {
                    frame.rememberStill()
                }
                function onStateChanged() {
                    if (!Capture.cameraOpen) {
                        Memories.refresh()
                        if (memoriesRoot.cameraWasOpen) {
                            // Step 3: closing on a last-shot thumbnail tap opens
                            // that picture instead of just clearing the
                            // selection; every other close still clears.
                            if (frame.pendingStillOpen.length > 0) {
                                var id = memoriesRoot.idForStillUrl(frame.pendingStillOpen)
                                frame.pendingStillOpen = ""
                                if (id.length > 0)
                                    Memories.select(id)
                                else
                                    Memories.clearSelection()
                            } else {
                                Memories.clearSelection()
                            }
                        }
                    }
                    memoriesRoot.cameraWasOpen = Capture.cameraOpen
                }
            }
            // Step 3: build an id-for-file-url lookup so a last-shot thumbnail
            // can open that picture. Hidden from paint; the MemoryDetail viewer
            // only needs the id its own select() resolves.
            Repeater {
                model: Memories.items
                delegate: Item {
                    required property string id
                    required property string fileUrl
                    Component.onCompleted: memoriesRoot.stillIdByUrl[fileUrl] = id
                    Component.onDestruction: {
                        if (memoriesRoot.stillIdByUrl[fileUrl] === id)
                            delete memoriesRoot.stillIdByUrl[fileUrl]
                    }
                }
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
            // never on the capture path. A named day is the set the traveler is
            // promoting; no day is the whole library, which only the developer
            // route asks for.
            Component.onCompleted: {
                if (frame.screeningDay === "")
                    Screening.screenAll()
                else
                    Screening.screenDay(frame.screeningDay)
            }
            // The verdicts and the overrides go with the gallery (K10), and
            // closeScreening() is where that happens for every exit.
            onBackRequested: frame.closeScreening()
        }
    }

    Component {
        id: inTownPage
        InTownScreen {
            onBackRequested: frame.closeInTown()
        }
    }

    Component {
        id: cameraViewPage
        CameraView {
            onLastStillActivated: frame.openStillFromCamera()
        }
    }

    Component {
        id: onboardingOverlayPage
        OnboardingOverlay {}
    }

    Component {
        id: tripEmptyPage
        TripEmptyPlate {}
    }

    Component {
        id: tripSelectPage
        TripSelectSheet {}
    }

    Component {
        id: tripCreatePage
        TripCreateSheet {}
    }

    Component {
        id: aboutSheetPage
        AboutSheet {}
    }

    Component {
        id: updateDialogPage
        UpdateDialog {}
    }

    // Brief 19 PR 6, K4. `Share this day with the trip` is live only while the
    // classifier is ready, and the ViewModel refuses the call otherwise, so this
    // handler runs only for a day the app is actually able to screen.
    Connections {
        target: Memories
        function onShareDayRequested(dayDate) {
            frame.openScreening(dayDate)
        }
    }

    Connections {
        target: Ports
        function onRowActivated(date) {
            frame.destination = "today"
            Today.selectDate(date)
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
