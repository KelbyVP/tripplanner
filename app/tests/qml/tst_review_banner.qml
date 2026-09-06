pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import TripPlanner
import TripPlanner.Memories
import TripPlanner.Skin

// The Today banner is the control app-spec 6.1 names for import review.
// It used to call dismissBanner, so the tray it existed to open never appeared.
// AppFrame cases live in tst_shell.qml: Pack's singleton is parented to the
// first engine that creates it, so a second file that builds AppFrame crashes.
TestCase {
    id: suite
    name: "ReviewBanner"
    when: windowShown
    width: 400
    height: 700

    function init() {
        Memories.closeTray()
    }

    function cleanup() {
        Memories.closeTray()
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

    Component {
        id: bannerComponent
        ReviewBanner {
            width: 400
            height: 36
        }
    }

    function test_banner_tap_opens_the_tray() {
        compare(Memories.trayOpen, false)
        var banner = createTemporaryObject(bannerComponent, suite)
        verify(banner)
        var tap = findNamed(banner, "reviewBannerTap")
        verify(tap)
        tap.clicked(null)
        compare(Memories.trayOpen, true)
    }
}
