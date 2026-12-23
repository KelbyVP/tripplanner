pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories
import TripPlanner.MemoriesUi
import TripPlanner.MemoryOverlays

// Loaded when the Memories tab is first shown. It is not part of the
// first-frame document. The memories list and the detail sheet play a captured take.
Item {
    id: memoriesRoot
    property var shell
    property string activeSubTab: "library"

    property bool cameraWasOpen: false
    property var stillIdByUrl: ({})
    function idForStillUrl(url) {
        var hit = memoriesRoot.stillIdByUrl[url]
        return hit === undefined ? "" : hit
    }
    function refresh() {
        Memories.refresh()
    }
    function closeTray() {
        Memories.closeTray()
    }

    Rectangle {
        id: subTabBar
        objectName: "memoriesSubTabBar"
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: Math.max(46, Math.ceil(Theme.sp(34)) + 12)
        color: Skin.kraft
        z: 1

        Flickable {
            anchors.centerIn: parent
            width: Math.min(parent.width - 16, subTabRow.implicitWidth)
            height: subTabRow.height
            contentWidth: subTabRow.implicitWidth
            clip: true

            Row {
                id: subTabRow
                spacing: 6

                Rectangle {
                    objectName: "memoriesTabLibrary"
                    readonly property bool active: memoriesRoot.activeSubTab === "library"
                    width: Math.max(64, libTabText.implicitWidth + 18)
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        id: libTabText
                        anchors.centerIn: parent
                        text: Memories.libraryLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: memoriesRoot.activeSubTab = "library"
                    }
                }

                Rectangle {
                    objectName: "memoriesTabJournal"
                    readonly property bool active: memoriesRoot.activeSubTab === "journal"
                    width: Math.max(64, journalTabText.implicitWidth + 18)
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        id: journalTabText
                        anchors.centerIn: parent
                        text: Memories.journalTabLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: memoriesRoot.activeSubTab = "journal"
                    }
                }

                Rectangle {
                    objectName: "memoriesTabAlbums"
                    readonly property bool active: memoriesRoot.activeSubTab === "albums"
                    width: Math.max(64, albumsTabText.implicitWidth + 18)
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        id: albumsTabText
                        anchors.centerIn: parent
                        text: Memories.albumsTabLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: memoriesRoot.activeSubTab = "albums"
                    }
                }

                Rectangle {
                    objectName: "memoriesTabPurge"
                    readonly property bool active: memoriesRoot.activeSubTab === "purge"
                    width: Math.max(64, purgeTabText.implicitWidth + 18)
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        id: purgeTabText
                        anchors.centerIn: parent
                        text: Memories.purgeTabLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: memoriesRoot.activeSubTab = "purge"
                    }
                }

                Rectangle {
                    objectName: "memoriesTabRetro"
                    readonly property bool active: memoriesRoot.activeSubTab === "retro"
                    width: Math.max(64, retroTabText.implicitWidth + 18)
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        id: retroTabText
                        anchors.centerIn: parent
                        text: Memories.retroTabLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: memoriesRoot.activeSubTab = "retro"
                    }
                }

                Rectangle {
                    objectName: "memoriesTabPeople"
                    width: Math.max(64, peopleTabText.implicitWidth + 18)
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        id: peopleTabText
                        anchors.centerIn: parent
                        text: Memories.peopleTabLabel
                        color: Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.openSearch()
                    }
                }
            }
        }
    }

    Item {
        anchors.top: subTabBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom

        MemoriesScreen {
            anchors.fill: parent
            visible: memoriesRoot.activeSubTab === "library"
        }
        MemoriesJournalView {
            anchors.fill: parent
            visible: memoriesRoot.activeSubTab === "journal"
        }
        MemoriesAlbumsView {
            anchors.fill: parent
            visible: memoriesRoot.activeSubTab === "albums"
        }
        MemoriesPurgeView {
            anchors.fill: parent
            visible: memoriesRoot.activeSubTab === "purge"
        }
        MemoriesRetroView {
            anchors.fill: parent
            visible: memoriesRoot.activeSubTab === "retro"
        }
    }

    MemoryDetail {
        anchors.fill: parent
        z: 5
    }
    PersonSearch {
        anchors.fill: parent
        z: 6
    }
    ReviewTray {
        anchors.fill: parent
        visible: Memories.trayOpen
        z: 7
    }
    Connections {
        target: memoriesRoot.shell
        function onDestinationChanged() {
            if (memoriesRoot.shell && memoriesRoot.shell.destination !== "memories")
                Memories.closeTray()
        }
    }
    Connections {
        target: Memories
        function onShareDayRequested(dayDate) {
            if (memoriesRoot.shell)
                memoriesRoot.shell.openScreening(dayDate)
        }
    }
    Connections {
        target: Capture
        function onRecentChanged() {
            Memories.refresh()
        }
        function onStillSaved() {
            if (memoriesRoot.shell)
                memoriesRoot.shell.rememberStill()
        }
        function onStateChanged() {
            if (!Capture.cameraOpen) {
                Memories.refresh()
                if (memoriesRoot.cameraWasOpen && memoriesRoot.shell) {
                    if (memoriesRoot.shell.pendingStillOpen.length > 0) {
                        var id = memoriesRoot.idForStillUrl(memoriesRoot.shell.pendingStillOpen)
                        memoriesRoot.shell.pendingStillOpen = ""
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
