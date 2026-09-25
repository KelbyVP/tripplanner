pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtTest
import TripPlanner.Skin

// K18: Photo/Video strip must change the shutter. A tap in video mode
// starts or stops video; it must not take a photo. Capture has no
// camera in this engine, so takePhoto from preview goes denied and
// startVideo from preview stays preview.
TestCase {
    name: "CameraView"
    when: windowShown
    width: 400
    height: 700

    function cleanup() {
        Capture.closeCamera()
        Capture.mode = "photo"
        Capture.facing = "rear"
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

    function shutterTap(root) {
        var shutter = findNamed(root, "cameraShutter")
        if (!shutter)
            return null
        var kids = shutter.children
        for (var i = 0; i < kids.length; ++i) {
            if (kids[i].pressed !== undefined)
                return kids[i]
        }
        return null
    }

    Component {
        id: hosted
        Window {
            width: 400
            height: 700
            visible: true
            CameraView {
                anchors.fill: parent
            }
        }
    }

    function test_video_mode_shutter_tap_is_not_a_photo() {
        var w = createTemporaryObject(hosted, this)
        verify(w)
        waitForRendering(w.contentItem)
        Capture.openCamera()
        compare(Capture.state, "preview")
        Capture.mode = "video"
        var tap = shutterTap(w)
        verify(tap)
        tap.clicked(null)
        compare(Capture.state, "preview")
    }

    function test_photo_mode_shutter_tap_still_takes_a_photo() {
        var w = createTemporaryObject(hosted, this)
        verify(w)
        waitForRendering(w.contentItem)
        Capture.openCamera()
        compare(Capture.mode, "photo")
        compare(Capture.state, "preview")
        var tap = shutterTap(w)
        verify(tap)
        tap.clicked(null)
        compare(Capture.state, "denied")
    }

    function test_toast_label_renders_capture_sentences() {
        // The capture sentences were write-only before cameraToast: every
        // terminal outcome on the device looked identical.
        var w = createTemporaryObject(hosted, this)
        verify(w)
        waitForRendering(w.contentItem)
        Capture.openCamera()
        // This engine has no media source: openCamera previews, and the
        // shutter's refusal is the one sentence it can produce for real.
        compare(Capture.state, "preview")
        Capture.takePhoto()
        compare(Capture.state, "denied")
        compare(Capture.toast, "Need the camera")
        var toast = findNamed(w, "cameraToast")
        verify(toast)
        verify(toast.visible)
        compare(toast.text, "Need the camera")
        // The toast is sticky until the controller replaces it; the label must
        // track the property either way, so an empty toast hides the label.
        compare(toast.visible, Capture.toast.length > 0)
    }

    function test_front_and_rear_switch_the_lens() {
        var w = createTemporaryObject(hosted, this)
        verify(w)
        waitForRendering(w.contentItem)
        Capture.openCamera()
        compare(Capture.facing, "rear")
        var front = findNamed(w, "cameraFacingFront")
        var rear = findNamed(w, "cameraFacingRear")
        verify(front)
        verify(rear)
        compare(front.text, "Front")
        compare(rear.text, "Rear")
        var taps = front.children
        var area = null
        for (var i = 0; i < taps.length; ++i) {
            if (taps[i].clicked !== undefined)
                area = taps[i]
        }
        verify(area)
        area.clicked(null)
        compare(Capture.facing, "front")
        var rearTaps = rear.children
        var rearArea = null
        for (var j = 0; j < rearTaps.length; ++j) {
            if (rearTaps[j].clicked !== undefined)
                rearArea = rearTaps[j]
        }
        verify(rearArea)
        rearArea.clicked(null)
        compare(Capture.facing, "rear")
    }
}
