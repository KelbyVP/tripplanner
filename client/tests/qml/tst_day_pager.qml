import QtQuick
import QtQuick.Window
import QtTest
import TripPlanner

// Today and FixtureTrip are process singletons. Every case restores
// the live day so later suites still see Halifax.
TestCase {
    id: suite
    name: "DayPager"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: todayComponent
        TodayScreen {
            width: 400
            height: 700
        }
    }

    Component {
        id: frameComponent
        // TestCase itself is not visible. Child.visible stays false.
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

    function openToday() {
        var page = createTemporaryObject(todayComponent, suite)
        verify(page)
        waitForRendering(page)
        return page
    }

    function init() {
        Today.selectLiveDay()
    }

    function cleanup() {
        Today.selectLiveDay()
    }

    function rectsOverlap(a, b) {
        return a.x < b.x + b.width && b.x < a.x + a.width
                && a.y < b.y + b.height && b.y < a.y + a.height
    }

    function test_date_and_ashore_do_not_overlap() {
        var page = createTemporaryObject(todayComponent, suite)
        page.width = 360
        page.height = 700
        verify(page)
        waitForRendering(page)
        var date = findNamed(page, "dateLabel")
        var ashore = findNamed(page, "ashoreRange")
        verify(date)
        verify(ashore)
        verify(date.width > 0)
        verify(ashore.width > 0)
        compare(rectsOverlap(date, ashore), false)
    }

    function test_next_day_cue_opens_sydney() {
        var page = openToday()
        var next = findNamed(page, "nextDayCue")
        verify(next)
        // Offscreen mouse injection does not hit the cue.
        next.clicked(null)
        compare(Today.dateLabel, "Tuesday, September 29")
    }

    function test_live_day_cue_returns_to_halifax() {
        var page = openToday()
        Today.selectNextDay()
        compare(Today.dateLabel, "Tuesday, September 29")
        var live = findNamed(page, "liveDayCue")
        verify(live)
        live.clicked(null)
        compare(Today.dateLabel, "Monday, September 28")
    }

    function test_leave_by_cue_hides_on_sea() {
        var frame = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(frame)
        waitForRendering(frame.contentItem)
        compare(Today.dateLabel, "Monday, September 28")
        compare(LeaveBy.hasLeaveBy, true)
        compare(LeaveBy.leaveBy, "3:05")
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
        var frame = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(frame)
        waitForRendering(frame.contentItem)
        Today.selectPrevDay()
        compare(LeaveBy.hasLeaveBy, false)
        compare(LeaveBy.leaveBy, "")
        Today.selectLiveDay()
        waitForRendering(frame.contentItem)
        compare(Today.dateLabel, "Monday, September 28")
        compare(LeaveBy.hasLeaveBy, true)
        compare(LeaveBy.leaveBy, "3:05")
        var cue = findNamed(frame, "leaveByCue")
        verify(cue)
        compare(cue.visible, LeaveBy.hasLeaveBy)
    }

    function test_first_day_disables_prev() {
        var page = openToday()
        while (Today.canGoPrev)
            Today.selectPrevDay()
        waitForRendering(page)
        compare(Today.canGoPrev, false)
        var prev = findNamed(page, "prevDayCue")
        verify(prev)
        compare(prev.enabled, false)
    }

    function test_last_day_disables_next() {
        var page = openToday()
        while (Today.canGoNext)
            Today.selectNextDay()
        waitForRendering(page)
        compare(Today.canGoNext, false)
        var next = findNamed(page, "nextDayCue")
        verify(next)
        compare(next.enabled, false)
    }

    function test_halifax_diary_head_is_tall() {
        // TestCase is not visible, so host Today in a Window.
        var frame = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(frame)
        waitForRendering(frame.contentItem)
        compare(Today.hasAshoreRange, true)
        compare(Today.ashoreRange, "ashore 8:00 – 4:30")
        var head = findNamed(frame, "diaryHead")
        var ashore = findNamed(frame, "ashoreRange")
        verify(head)
        verify(ashore)
        compare(head.height, Theme.diaryHeadWithAshore)
        compare(ashore.visible, true)
    }

    function test_sync_chip_slot_is_on_the_frame() {
        var page = openToday()
        compare(findNamed(page, "syncChip"), null)
        compare(findNamed(page, "statusStrip"), null)

        var frame = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(frame)
        waitForRendering(frame.contentItem)
        var strip = findNamed(frame, "statusStrip")
        var chip = findNamed(frame, "syncChip")
        verify(strip)
        verify(chip)
        compare(Today.syncChip, "")
        compare(chip.text, "")
        compare(strip.visible, false)
    }

    function test_sea_day_diary_head_is_short() {
        var frame = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(frame)
        waitForRendering(frame.contentItem)
        Today.selectPrevDay()
        waitForRendering(frame.contentItem)
        compare(Today.hasAshoreRange, false)
        compare(Today.ashoreRange, "")
        var head = findNamed(frame, "diaryHead")
        var ashore = findNamed(frame, "ashoreRange")
        verify(head)
        verify(ashore)
        compare(head.height, Theme.diaryHeadDateOnly)
        verify(!ashore.visible || ashore.height === 0)
    }
}
