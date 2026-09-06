pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import TripPlanner
import TripPlanner.Memories
import TripPlanner.Skin

TestCase {
    name: "MemoryDetail"
    when: windowShown
    width: 400
    height: 700

    function cleanup() {
        Memories.closeTrash()
        Memories.clearSelection()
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
        id: detail
        MemoryDetail {
            width: 400
            height: 700
        }
    }

    function test_restore_stays_off_until_a_trash_row() {
        var item = createTemporaryObject(detail, this)
        verify(item)
        var restore = findNamed(item, "memoryRestore")
        verify(restore)
        compare(restore.visible, false)
        Memories.openTrash()
        compare(restore.visible, false)
    }
}
