pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtTest
import TripPlanner.Skin

// ViewModel → QML. Ports, Pack and Memories each have this case. Capture
// shipped a blank overlay because the C++ property had tests and the bind
// did not: deleting `text: Capture.emptyLine` left every C++ test green.
TestCase {
    name: "CaptureScreen"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: screen
        CaptureScreen {
            width: 400
            height: 700
        }
    }

    function cleanup() {
        Capture.closeImport()
    }

    function findNamed(root, name) {
        if (!root)
            return null
        if (root.objectName === name)
            return root
        var kids = root.children
        if (kids) {
            for (var i = 0; i < kids.length; ++i) {
                var hit = findNamed(kids[i], name)
                if (hit)
                    return hit
            }
        }
        if (root.contentItem) {
            var viaContent = findNamed(root.contentItem, name)
            if (viaContent)
                return viaContent
        }
        return null
    }

    Component {
        id: hosted
        Window {
            width: 400
            height: 700
            visible: true
            CaptureScreen {
                anchors.fill: parent
            }
        }
    }

    function test_empty_plate_binds_capture_empty_line() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(item.objectName, "captureScreen")
        var empty = findNamed(item, "captureEmpty")
        verify(empty)
        compare(empty.text, Capture.emptyLine)
    }

    function test_the_list_binds_recent_model() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var list = findNamed(item, "captureRecent")
        verify(list)
        compare(list.model, Capture.recentModel)
    }

    function test_import_sheet_follows_import_open() {
        // `visible` is effective through the parent chain, so a TestCase
        // child always reads false. A shown Window is the seam the bind
        // actually paints on.
        var w = createTemporaryObject(hosted, this)
        verify(w)
        waitForRendering(w.contentItem)
        var sheet = findNamed(w, "importSheet")
        verify(sheet)
        compare(Capture.importOpen, false)
        compare(sheet.visible, false)
        Capture.openImport()
        compare(Capture.importOpen, true)
        compare(sheet.visible, true)
        Capture.closeImport()
        compare(sheet.visible, false)
    }
}
