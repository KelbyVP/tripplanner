pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import TripPlanner.Pack
import TripPlanner.Skin

TestCase {
    name: "PackScreen"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: screen
        PackScreen {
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

    function test_empty_plate_binds_pack_empty_line() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(item.showingEmpty, true)
        compare(Pack.isEmpty, true)
        var empty = findNamed(item, "packEmpty")
        verify(empty)
        compare(empty.text, Pack.emptyLine)
        compare(Pack.emptyLine, "No plan on the server.")
    }

    function test_the_list_binds_pack_lines() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var list = findNamed(item, "packList")
        verify(list)
        compare(list.model, Pack.lines)
    }
}
