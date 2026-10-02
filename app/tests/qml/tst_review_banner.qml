pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtTest
import TripPlanner
import TripPlanner.Memories
import TripPlanner.MemoryOverlays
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
        Memories.closeSearch()
    }

    function cleanup() {
        Memories.closeTray()
        Memories.closeSearch()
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

    function test_banner_dismiss_does_not_open_the_tray() {
        compare(Memories.trayOpen, false)
        var banner = createTemporaryObject(bannerComponent, suite)
        verify(banner)
        var dismiss = findNamed(banner, "reviewBannerDismiss")
        verify(dismiss)
        dismiss.clicked(null)
        compare(Memories.trayOpen, false)
    }

    Component {
        id: trayComponent
        ReviewTray {
            width: 400
            height: 700
        }
    }

    function test_the_list_binds_tray_model() {
        var tray = createTemporaryObject(trayComponent, suite)
        verify(tray)
        var list = findNamed(tray, "reviewTrayList")
        verify(list)
        compare(list.model, Memories.tray)
    }

    Component {
        id: searchWindow
        Window {
            width: 400
            height: 700
            visible: true
            PersonSearch {
                anchors.fill: parent
            }
        }
    }

    function test_person_search_follows_search_open() {
        // `visible` is effective through the parent chain, so a TestCase
        // child always reads false. A shown Window is the seam the bind
        // actually paints on.
        compare(Memories.searchOpen, false)
        var w = createTemporaryObject(searchWindow, suite)
        verify(w)
        waitForRendering(w.contentItem)
        var sheet = findNamed(w, "personSearch")
        verify(sheet)
        compare(sheet.visible, false)
        Memories.openSearch()
        compare(Memories.searchOpen, true)
        compare(sheet.visible, true)
        var matches = findNamed(sheet, "personMatches")
        verify(matches)
        compare(matches.model, Memories.matches)
        compare(matches.count, 0)
        Memories.closeSearch()
        compare(sheet.visible, false)
    }
}
