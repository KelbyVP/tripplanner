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
        var back = findNamed(item, "memoryBackTap")
        verify(back)
        back.clicked(null)
        compare(selectionSpy.count, 1)
    }

    // B1 review replica: a pan is only real if the still actually moves.
    // Scale is a transform, so it works even on an anchored item; position
    // writes do not. Drive a real drag at zoom and assert the image moved.
    function test_pan_zoomed_still_actually_moves_the_image() {
        var w = createTemporaryObject(hostedDetail, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        Memories.select("shot_1")
        item.visible = true
        var still = findNamed(item, "memoryStill")
        verify(still)
        // This engine has no photo file behind the selection, so make the
        // still event-visible directly: what is under test is the pan, not
        // the data path.
        still.visible = true
        still.scale = 2
        compare(still.x, 0)
        compare(still.y, 0)
        var frame = findNamed(item, "memoryStillFrame")
        var p = frame.mapToItem(item, frame.width / 2, frame.height / 2)
        mousePress(item, p.x, p.y)
        for (var i = 1; i <= 8; ++i)
            mouseMove(item, p.x + i * 8, p.y + i * 6)
        mouseRelease(item, p.x + 64, p.y + 48)
        // The release stays inside the frame, so this drag must not be read
        // as a dismissal (no source change, no position reset).
        verify(still.x > 10)
        verify(still.y > 10)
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
        compare(pinch.rotationAxis.enabled, false)
        verify(drag)
        compare(drag.target, still)
        compare(drag.xAxis.enabled, still.scale > 1.01)
        compare(drag.yAxis.enabled, still.scale > 1.01)
    }

    function test_reset_fits_the_still_again() {
        var item = createTemporaryObject(detail, this)
        verify(item)
        var still = findNamed(item, "memoryStill")
        verify(still)
        still.scale = 3
        still.x = 30
        still.y = 20
        compare(still.scale, 3)
        var reset = findNamed(item, "memoryReset")
        verify(reset)
        reset.children[0].clicked(null)
        compare(still.scale, 1)
        compare(still.rotation, 0)
        compare(still.x, 0)
        compare(still.y, 0)
        var back = findNamed(item, "memoryBack")
        verify(back)
        compare(back.text, Memories.backLabel)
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

    // Step 1 (finding 1/16): the detail plays video and shows the stored voice
    // transcript. These surfaces are children of the always-instantiated detail,
    // so their presence is structural; the data they bind is pinned by the C++
    // model tests.
    function test_video_detail_has_its_own_play_surface_and_mark() {
        var item = createTemporaryObject(detail, this)
        verify(item)
        var host = findNamed(item, "detailVideoHost")
        verify(host)
        compare(host.visible, false) // until a video is selected
        var video = findNamed(item, "detailVideo")
        verify(video)
        compare(video.source, Memories.selectedSource)
        var mark = findNamed(item, "detailPlayMark")
        verify(mark)
        // Hidden with no video selected (effective visibility follows the host).
        compare(mark.visible, false)
    }

    function test_voice_detail_binds_the_stored_transcript() {
        var item = createTemporaryObject(detail, this)
        verify(item)
        // The transcript is a bind, not a literal: it reads the stored line and
        // only paints for a voice kind. The stored value is covered by the C++
        // selection test; here the wiring is pinned.
        var transcript = findNamed(item, "memoryTranscript")
        verify(transcript)
        compare(transcript.text, Memories.selectedTranscript)
        compare(transcript.visible, false) // no voice selected yet
    }
}
