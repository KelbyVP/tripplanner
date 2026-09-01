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

TestCase {
    id: suite
    name: "Shell"
    when: windowShown
    width: 400
    height: 700

    function init() {
        Today.selectLiveDay()
    }

    function cleanup() {
        Today.selectLiveDay()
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

    function test_destinations_carry_every_tab() {
        compare(Destinations.tabs.length, 4)
        compare(Destinations.indexOf("memories"), 3)
        compare(Destinations.indexOf("nowhere"), 0)
    }

    function test_destinations_has_only_tab_ids() {
        compare(Destinations.has("today"), true)
        compare(Destinations.has("ports"), true)
        compare(Destinations.has("pack"), true)
        compare(Destinations.has("memories"), true)
        compare(Destinations.has("leaveby"), false)
        compare(Destinations.has("capture"), false)
        compare(Destinations.has("nowhere"), false)
    }

    function test_destinations_rows_carry_page() {
        compare(Destinations.tabs[0].page, "today")
        compare(Destinations.tabs[1].id, "ports")
        compare(Destinations.tabs[1].page, "ports")
        compare(Destinations.tabs[1].stubLine, "")
        compare(Destinations.tabs[1].launch, undefined)
        compare(Destinations.tabs[0].dark, undefined)
        compare(Destinations.tabOf("ports").page, "ports")
        compare(Destinations.tabs[2].page, "pack")
        compare(Destinations.tabs[2].stubLine, "")
        compare(Destinations.tabs[3].page, "memories")
        compare(Destinations.tabs[3].stubLine, "")
        compare(Destinations.tabOf("today").page, "today")
        compare(Destinations.tabOf("nowhere").id, "today")
    }

    Component {
        id: frameComponent
        AppFrame {
            width: 400
            height: 700
        }
    }

    Component {
        id: windowFrame
        Window {
            width: 400
            height: 700
            visible: true
            property alias initialPage: hostedFrame.initialPage
            AppFrame {
                id: hostedFrame
                anchors.fill: parent
            }
        }
    }

    function test_page_leaveby_opens_stack_not_ports() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "leaveby" })
        verify(f)
        compare(f.leaveByOpen, true)
        compare(f.destination, "today")
        compare(f.onDarkPage, true)
        verify(findNamed(f, "leaveByScreen"))
    }

    function test_page_ports_opens_empty_screen() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "ports" })
        verify(f)
        compare(f.leaveByOpen, false)
        compare(f.destination, "ports")
        compare(f.onDarkPage, false)
        compare(findNamed(f, "leaveByScreen"), null)
        verify(findNamed(f, "portsScreen"))
        compare(Ports.isEmpty, true)
        compare(Ports.emptyLine, "No ports yet")
    }

    function test_page_pack_opens_empty_screen() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "pack" })
        verify(f)
        compare(f.leaveByOpen, false)
        compare(f.destination, "pack")
        compare(f.onDarkPage, false)
        verify(findNamed(f, "packScreen"))
        compare(Pack.isEmpty, true)
        compare(Pack.emptyLine, "No plan on the server.")
    }

    function test_back_closes_leaveby() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "leaveby" })
        verify(f)
        compare(f.leaveByOpen, true)
        var screen = findNamed(f, "leaveByScreen")
        verify(screen)
        screen.backRequested()
        compare(f.leaveByOpen, false)
    }

    function test_tab_click_closes_leaveby() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "leaveby" })
        verify(f)
        compare(f.leaveByOpen, true)
        var nav = findNamed(f, "bottomNav")
        verify(nav)
        nav.tabClicked("ports")
        compare(f.leaveByOpen, false)
        compare(f.destination, "ports")
    }

    function test_page_capture_opens_overlay_not_a_tab() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "capture" })
        verify(f)
        compare(f.captureOpen, true)
        compare(f.destination, "today")
        compare(f.onDarkPage, false)
        verify(findNamed(f, "captureScreen"))
    }

    function test_back_closes_capture() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "capture" })
        verify(f)
        compare(f.captureOpen, true)
        var screen = findNamed(f, "captureScreen")
        verify(screen)
        screen.backRequested()
        compare(f.captureOpen, false)
    }

    function test_tab_click_closes_capture() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "capture" })
        verify(f)
        compare(f.captureOpen, true)
        var nav = findNamed(f, "bottomNav")
        verify(nav)
        nav.tabClicked("ports")
        compare(f.captureOpen, false)
        compare(f.destination, "ports")
    }

    function test_leaveby_card_uses_border_color() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "leaveby" })
        verify(f)
        waitForRendering(f)
        var card = findNamed(f, "leaveByCard")
        verify(card)
        compare(card.color.toString(), LeaveBy.borderColor.toString())
    }

    function test_today_cue_opens_leaveby() {
        Today.selectLiveDay()
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        waitForRendering(f)
        compare(f.leaveByOpen, false)
        var cue = findNamed(f, "leaveByCue")
        verify(cue)
        verify(cue.width > 0)
        cue.clicked(null)
        compare(f.leaveByOpen, true)
        verify(findNamed(f, "leaveByScreen"))
    }

    function test_leave_by_cue_hides_on_sea() {
        var frame = createTemporaryObject(windowFrame, suite, { initialPage: "today" })
        verify(frame)
        waitForRendering(frame.contentItem)
        compare(Today.dateLabel, "Monday, September 28")
        compare(LeaveBy.hasLeaveBy, true)
        compare(LeaveBy.leaveBy, "3:58")
        var cue = findNamed(frame, "leaveByCue")
        verify(cue)
        compare(cue.visible, LeaveBy.hasLeaveBy)
        Today.selectPrevDay()
        waitForRendering(frame.contentItem)
        compare(LeaveBy.hasLeaveBy, false)
        compare(LeaveBy.leaveBy, "")
        compare(cue.visible, LeaveBy.hasLeaveBy)
    }

    function test_leave_by_cue_shows_on_live() {
        var frame = createTemporaryObject(windowFrame, suite, { initialPage: "today" })
        verify(frame)
        waitForRendering(frame.contentItem)
        Today.selectPrevDay()
        compare(LeaveBy.hasLeaveBy, false)
        compare(LeaveBy.leaveBy, "")
        Today.selectLiveDay()
        waitForRendering(frame.contentItem)
        compare(Today.dateLabel, "Monday, September 28")
        compare(LeaveBy.hasLeaveBy, true)
        compare(LeaveBy.leaveBy, "3:58")
        var cue = findNamed(frame, "leaveByCue")
        verify(cue)
        compare(cue.visible, LeaveBy.hasLeaveBy)
    }

    Repeater {
        id: occasionProbe
        model: Today.occasions
        delegate: Item {
            required property string clock
            required property string meridiem
            required property string name
            required property string note
            required property string eyebrow
            required property bool critical
        }
    }

    function test_diary_roles_reach_qml() {
        compare(occasionProbe.itemAt(3).clock, "3:40")
        compare(occasionProbe.itemAt(3).meridiem, "pm")
        compare(occasionProbe.itemAt(3).critical, true)
        compare(occasionProbe.itemAt(3).eyebrow, "DON'T MISS THE BOAT")
        compare(occasionProbe.itemAt(0).critical, false)
        compare(occasionProbe.itemAt(0).note, "Garden Cafe, deck 15")
    }

    function test_journal_chrome_reaches_qml() {
        compare(Today.journalLine, "Escape · day 3 of 17")
        compare(Today.stampPlace, "HALIFAX")
        compare(Today.stampRegion, "CANADA")
        compare(Today.stampDate, "28 SEP 2026")
        compare(Today.postcardCaption, "Lobster boats on the harbor.")
        compare(Today.ashoreRange, "ashore 8:00 – 4:30")
    }

    function test_view_models_reach_qml() {
        compare(Today.fixtureBanner, "design fixture - not sync")
        verify(Today.occasions !== null)
        compare(occasionProbe.count, 5)
        compare(Today.dateLabel, "Monday, September 28")
        compare(LeaveBy.leaveBy, "3:58")
        compare(LeaveBy.fixtureBanner, "design fixture - not sync")
    }
}
