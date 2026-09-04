import QtQuick
import QtQuick.Window
import QtTest
import TripPlanner
import TripPlanner.Today
import TripPlanner.LeaveBy
import TripPlanner.Ports
import TripPlanner.Pack
import TripPlanner.Memories
import TripPlanner.Skin

// TDD 01 step 3.12, gap S32. The client gate exercised one form factor. This
// suite drives the shell at every width class app-spec 3.1 names, and at the
// 200% text scale app-spec 2.3 requires, and it is a gate step of its own so a
// dropped class is visible on the PASS line rather than buried in a suite.
//
// client/tools/width_class_check.ps1 cross-checks the tags below against
// kit/LayoutCatalogue.cpp, so a class cannot leave this file quietly.
TestCase {
    id: suite
    name: "WidthMatrix"
    when: windowShown
    width: 400
    height: 700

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
        if (root.contentItem)
            return findNamed(root.contentItem, name)
        return null
    }

    Component {
        id: hostWindow
        Window {
            property alias frameItem: hosted
            visible: true
            AppFrame {
                id: hosted
                anchors.fill: parent
            }
        }
    }

    function cleanup() {
        Viewport.textScale = 1.0
    }

    function test_width_class_data() {
        return [
            { tag: "compact", w: 400, h: 900, panes: 1,
              nav: "bottom", sheet: "bottom", margin: 16 },
            { tag: "medium", w: 800, h: 900, panes: 2,
              nav: "rail", sheet: "bottom", margin: 24 },
            { tag: "expanded", w: 1600, h: 1000, panes: 3,
              nav: "rail", sheet: "dialog", margin: 24 },
        ]
    }

    function test_width_class(data) {
        var w = createTemporaryObject(hostWindow, suite,
                                      { width: data.w, height: data.h })
        verify(w)
        waitForRendering(w.contentItem)

        compare(Viewport.sizeClass, data.tag)
        compare(Viewport.paneCount, data.panes)
        compare(Viewport.navStyle, data.nav)
        compare(Viewport.sheetStyle, data.sheet)
        compare(Viewport.screenMarginDp, data.margin)
        compare(Viewport.compact, data.tag === "compact")

        // Nothing the shell draws may run past the frame it was given. This is
        // the check a single-form-factor gate could never make.
        var frame = w.frameItem
        var nav = findNamed(w, "bottomNav")
        verify(nav)
        verify(nav.width > 0)
        verify(nav.width <= frame.width)
        var bar = findNamed(w, "persistentFrame")
        verify(bar)
        verify(bar.width <= frame.width)
    }

    function test_two_hundred_percent_text_scale_data() {
        return test_width_class_data()
    }

    function test_two_hundred_percent_text_scale(data) {
        // app-spec 2.3: type scales to 200% without a clipped screen.
        var w = createTemporaryObject(hostWindow, suite,
                                      { width: data.w, height: data.h })
        verify(w)
        Viewport.textScale = 2.0
        compare(Viewport.textScale, 2.0)
        waitForRendering(w.contentItem)

        var frame = w.frameItem
        var nav = findNamed(w, "bottomNav")
        verify(nav)
        verify(nav.width <= frame.width)
        var bar = findNamed(w, "persistentFrame")
        verify(bar)
        verify(bar.width <= frame.width)
        // The structural answer is a width question and must not move when
        // type grows.
        compare(Viewport.sizeClass, data.tag)
    }
}
