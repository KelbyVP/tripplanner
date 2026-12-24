pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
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

    Component {
        id: hosted
        Window {
            width: 400
            height: 700
            visible: true
            PackScreen {
                anchors.fill: parent
            }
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

    function test_offline_plan_and_why_tap_when_editable() {
        var w = createTemporaryObject(hosted, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)

        var genBtn = findNamed(item, "packGenerateEmptyBtn")
        verify(genBtn)
        mouseClick(genBtn, genBtn.width / 2, genBtn.height / 2)
        waitForRendering(w.contentItem)

        compare(Pack.isEmpty, false)
        compare(Pack.canEdit, true)

        var whyTap = findNamed(item, "packWhyTap0")
        verify(whyTap)
        mouseClick(whyTap, whyTap.width / 2, whyTap.height / 2)
        verify(Pack.whyLead.length > 0)
        Pack.closeWhy()
        compare(Pack.whyLead, "")

        // Clean up generated items so singleton returns to empty at rest
        var ids = []
        var count = Pack.lines.rowCount()
        for (var i = 0; i < count; ++i) {
            var idx = Pack.lines.index(i, 0)
            ids.push(Pack.lines.data(idx, 257))
        }
        for (var j = 0; j < ids.length; ++j)
            Pack.removeCustomItem(String(ids[j]))
        compare(Pack.isEmpty, true)
    }
}
