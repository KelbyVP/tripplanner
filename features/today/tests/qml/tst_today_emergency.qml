import QtQuick
import QtTest
import TripPlanner.Today
import TripPlanner.Skin

// Brief 23 PR 3. The ashore chip is a land-day-only entry into the port
// emergency sheet, opened pre-targeted to the day's port call. The harness
// reads the fixture, whose live day is Halifax, so the chip is tappable for
// real here; a sea day is two selectNextDay calls away (Sydney is land too).
// Offscreen mouse injection does not hit the diary cues (DayPager's finding),
// so the tap fires the cue's own signal, the same seam the pager uses. And
// `visible` is effective through the parent chain, so a TestCase child always
// reads false - the chip's land-day pin is read inside a shown Window, the
// same seam the voyage card tests document.
TestCase {
    id: suite
    name: "TodayEmergencyEntry"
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
        id: windowToday
        Window {
            width: 400
            height: 700
            visible: true
            TodayScreen {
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
        Today.selectLiveDay()
        var window = createTemporaryObject(windowToday, suite)
        verify(window)
        var screen = window.contentItem.children[0]
        verify(screen)
        waitForRendering(screen)
        return screen
    }

    function cleanup() {
        Today.selectLiveDay()
    }

    function test_ashore_chip_is_visible_exactly_on_land_days() {
        var page = openToday()
        var chip = findNamed(page, "ashoreChip")
        verify(chip)
        compare(Today.isLandDay, true)
        compare(chip.visible, true)
        Today.selectNextDay()
        Today.selectNextDay()
        compare(Today.isLandDay, false)
        compare(chip.visible, false)
    }

    function test_chip_opens_the_sheet_for_the_days_port() {
        var page = openToday()
        var cue = findNamed(page, "ashoreChipCue")
        verify(cue)
        var sheet = page.emergencySheet
        verify(sheet)
        verify(!sheet.opened)
        cue.clicked(null)
        wait(500)
        verify(sheet.opened)
        compare(EmergencyPort.portName, Today.portName)
        compare(EmergencyPort.portName, "Halifax")
    }
}
