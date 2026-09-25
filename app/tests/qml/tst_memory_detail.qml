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

    // `visible` is effective through the parent chain, so a TestCase child
    // always reads false (tst_capture_screen's note). A shown Window is the
    // seam real mouse events deliver on.
    Component {
        id: hostedDetail
        Window {
            width: 400
            height: 700
            visible: true
            MemoryDetail {
                anchors.fill: parent
            }
        }
    }

    SignalSpy {
        id: selectionSpy
        target: Memories
        signalName: "selectionChanged"
    }

    function test_tap_on_the_still_does_not_dismiss_the_detail() {
        var w = createTemporaryObject(hostedDetail, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        // This engine has no capture index, so drive a selection by id and
        // make the detail visible directly: what is under test is the tap
        // routing, not the data path.
        Memories.select("shot_1")
        item.visible = true
        var stage = findNamed(item, "memoryStillFrame")
        verify(stage)
        selectionSpy.clear()
        var p = stage.mapToItem(item, stage.width / 2, stage.height / 2)
        mouseClick(item, p.x, p.y)
        compare(selectionSpy.count, 0)
        // A tap beside the picture still closes the detail on purpose.
        mouseClick(item, item.width / 2, item.height - 6)
        compare(selectionSpy.count, 1)
    }

    function test_still_carries_pinch_and_drag_handlers() {
        var item = createTemporaryObject(detail, this)
        verify(item)
        var still = findNamed(item, "memoryStill")
        verify(still)
        var pinch = null
        var drag = null
        for (var i = 0; i < still.data.length; ++i) {
            var kid = still.data[i]
            if (kid.objectName === "memoryStillPinch")
                pinch = kid
            if (kid.objectName === "memoryStillDrag")
                drag = kid
        }
        verify(pinch)
        compare(pinch.target, still)
        compare(pinch.minimumScale, 1)
        compare(pinch.maximumScale, 5)
        verify(drag)
        compare(drag.target, still)
        compare(drag.xAxis.enabled, still.scale > 1.01)
        compare(drag.yAxis.enabled, still.scale > 1.01)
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
