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


    // Every item that paints type, in the live shell. `text !== undefined`
    // keeps the walk to real labels rather than to every object that happens
    // to expose a font group.
    function collectType(root, out) {
        if (!root)
            return out
        if (root.text !== undefined && root.font !== undefined
                && root.font.pixelSize > 0)
            out.push(root)
        var kids = root.children
        if (kids) {
            for (var i = 0; i < kids.length; ++i)
                collectType(kids[i], out)
        }
        if (root.contentItem)
            collectType(root.contentItem, out)
        return out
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
        waitForRendering(w.contentItem)

        var frame = w.frameItem
        var nav = findNamed(w, "bottomNav")
        verify(nav)
        var col = findNamed(w, "tabColumn")
        verify(col)
        var colAtOne = col.height
        verify(colAtOne > 0)

        Viewport.textScale = 2.0
        compare(Viewport.textScale, 2.0)
        waitForRendering(w.contentItem)

        verify(nav.width > 0)
        verify(nav.width <= frame.width)
        var bar = findNamed(w, "persistentFrame")
        verify(bar)
        verify(bar.width <= frame.width)
        // The nav's label column has to answer the text scale - a literal size
        // in the bar leaves it exactly as tall as it was - and having answered
        // it, it still has to fit the bar. That second half is the no-clipped-
        // screen claim of app-spec 2.3, measured on the shipped 64 dp bar.
        verify(col.height > colAtOne)
        verify(col.height <= nav.height)
        // The structural answer is a width question and must not move when
        // type grows.
        compare(Viewport.sizeClass, data.tag)
    }

    function test_type_reaches_two_hundred_percent_data() {
        return test_width_class_data()
    }

    function test_type_reaches_two_hundred_percent(data) {
        // app-spec 2.3, gap S31 / defect D-7. The width half of this matrix
        // answers width questions, which hold at any text scale, so it could
        // never fail on type. This case reads the type the shell actually
        // paints: a literal font.pixelSize cannot move, so nothing but a size
        // routed through Viewport's scale passes it.
        var w = createTemporaryObject(hostWindow, suite,
                                      { width: data.w, height: data.h })
        verify(w)
        waitForRendering(w.contentItem)

        var items = collectType(w, [])
        verify(items.length >= 6)
        var before = []
        for (var i = 0; i < items.length; ++i)
            before.push(items[i].font.pixelSize)

        Viewport.textScale = 2.0
        compare(Viewport.textScale, 2.0)
        waitForRendering(w.contentItem)

        for (var j = 0; j < items.length; ++j) {
            // pixelSize is an int, so a scaled odd size loses at most one
            // pixel to truncation. Unrouted type answers `before[j]`, which
            // fails for every size of one pixel or more.
            verify(items[j].font.pixelSize >= 2 * before[j] - 1)
        }
    }
}
