pragma ComponentBehavior: Bound
import QtQuick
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
        return null
    }

    function test_empty_plate_binds_capture_empty_line() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(item.objectName, "captureScreen")
        var empty = findNamed(item, "captureEmpty")
        verify(empty)
        compare(empty.text, Capture.emptyLine)
    }
}
