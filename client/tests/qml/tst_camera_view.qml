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
        var flip = findNamed(w, "cameraFlip")
        verify(flip)
        var area = null
        var taps = flip.children
        for (var i = 0; i < taps.length; ++i) {
            if (taps[i].clicked !== undefined)
                area = taps[i]
        }
        verify(area)
        area.clicked(null)
        compare(Capture.facing, "front")
        area.clicked(null)
        compare(Capture.facing, "rear")
    }

    function test_flash_and_last_still_wait_for_a_saved_photo() {
        // After the shutter something visible must happen: a saved still
        // flashes the viewfinder and parks its own thumbnail on the chrome.
        // A refused shutter is not a saved still - neither may happen.
        var w = createTemporaryObject(hosted, this)
        verify(w)
        waitForRendering(w.contentItem)
        Capture.openCamera()
        compare(Capture.state, "preview")
        var flash = findNamed(w, "shutterFlash")
        verify(flash)
        compare(flash.opacity, 0)
        var last = findNamed(w, "cameraLastStill")
        verify(last)
        compare(last.visible, false)
        compare(last.source, Capture.lastStillUrl)
        Capture.takePhoto()
        compare(Capture.state, "denied")
        compare(flash.opacity, 0)
        compare(last.visible, Capture.lastStillUrl.length > 0)
        compare(last.visible, false)
    }

    function test_flip_is_the_standard_glyph_without_a_word() {
        var w = createTemporaryObject(hosted, this)
        verify(w)
        waitForRendering(w.contentItem)
        Capture.openCamera()
        var flip = findNamed(w, "cameraFlip")
        verify(flip)
        verify(flip.visible)
        // The Android camera-switch control: two arrows circling, no text.
        var texts = 0
        var scan = function(node) {
            if (!node)
                return
            if (node.text !== undefined && node.text.length > 0)
                ++texts
            var kids = node.children
            for (var i = 0; i < kids.length; ++i)
                scan(kids[i])
        }
        scan(flip)
        compare(texts, 0)
    }
}
