import QtQuick
import QtTest
import TripPlanner
import TripPlanner.Skin

// Bottom nav: the only always-visible navigation control on the phone.
TestCase {
    id: suite
    name: "JillBottomNav"
    when: windowShown
    width: 400
    height: 80

    Component {
        id: navComponent
        JillBottomNav {
            width: 400
            height: 80
        }
    }

    function test_defaults_to_today() {
        var nav = createTemporaryObject(navComponent, suite)
        verify(nav)
        compare(nav.activeTab, "today")
        compare(nav.dark, false)
    }

    function test_accepts_every_tab_id() {
        var nav = createTemporaryObject(navComponent, suite)
        var tabs = ["today", "ports", "pack", "memories"]
        for (var i = 0; i < tabs.length; ++i) {
            nav.activeTab = tabs[i]
            compare(nav.activeTab, tabs[i])
        }
    }

    function test_dark_flag_changes_ground() {
        var nav = createTemporaryObject(navComponent, suite)
        var light = nav.color.toString()
        nav.dark = true
        verify(nav.color.toString() !== light)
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

    function test_tab_clicked_signal_carries_the_tab() {
        var nav = createTemporaryObject(navComponent, suite)
        verify(nav)
        waitForRendering(nav)
        var spy = createTemporaryQmlObject(
            'import QtTest; SignalSpy {}', suite)
        spy.target = nav
        spy.signalName = "tabClicked"

        var hit = findNamed(nav, "tabHit-ports")
        verify(hit)
        verify(hit.width > 0)
        // Offscreen mouse injection does not hit the bar. Fire the tap
        // on the Ports MouseArea, the same way Today taps leaveByCue.
        hit.clicked(null)
        compare(spy.count, 1)
        compare(spy.signalArguments[0][0], "ports")
    }
}
