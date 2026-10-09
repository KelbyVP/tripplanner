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
