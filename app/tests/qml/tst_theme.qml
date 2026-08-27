import QtQuick
import QtTest
import TripPlanner
import TripPlanner.Today
import TripPlanner.LeaveBy
import TripPlanner.Skin

// Skin is the only colour source. Theme holds geometry, motion, and
// derived alphas.
TestCase {
    id: suite
    name: "Theme"
    when: windowShown
    width: 400
    height: 700

    function init() {
        Today.selectLiveDay()
    }

    function cleanup() {
        Today.selectLiveDay()
    }

    function test_skin_exposes_its_tokens() {
        verify(Skin.skinId.length > 0)
        verify(Skin.skinName.length > 0)
        verify(Skin.ok !== undefined)
        verify(Skin.stampFill !== undefined)
    }

    function test_ladder_fills_are_distinct() {
        var ids = ["programme", "port", "deck", "night", "plain"]
        for (var i = 0; i < ids.length; ++i) {
            Skin.setSkin(ids[i])
            verify(Skin.ok.toString() !== Skin.warn.toString())
            verify(Skin.warn.toString() !== Skin.alert.toString())
            verify(Skin.ok.toString() !== Skin.alert.toString())
        }
        Skin.setSkin("programme")
    }

    function test_skin_change_reaches_qml() {
        var before = Skin.skinId
        Skin.setSkin("night")
        compare(Skin.skinId, "night")
        verify(Skin.kraft !== undefined)

        Skin.setSkin(before)
        compare(Skin.skinId, before)
    }

    function test_unknown_skin_falls_back() {
        Skin.setSkin("no-such-skin")
        compare(Skin.skinId, "programme")
    }

    function test_destinations_carry_every_tab() {
        compare(Destinations.tabs.length, 4)
        compare(Destinations.indexOf("memories"), 3)
        // An unknown id reads as Today, so the shell never shows a blank page.
        compare(Destinations.indexOf("nowhere"), 0)
    }

    function test_destinations_has_only_tab_ids() {
        compare(Destinations.has("today"), true)
        compare(Destinations.has("ports"), true)
        compare(Destinations.has("pack"), true)
        compare(Destinations.has("memories"), true)
        compare(Destinations.has("leaveby"), false)
        compare(Destinations.has("nowhere"), false)
    }

    function test_destinations_rows_carry_page() {
        compare(Destinations.tabs[0].page, "today")
        compare(Destinations.tabs[1].id, "ports")
        compare(Destinations.tabs[1].page, "stub")
        verify(Destinations.tabs[1].stubLine.length > 0)
        compare(Destinations.tabs[1].launch, undefined)
        compare(Destinations.tabs[0].dark, undefined)
        compare(Destinations.tabOf("ports").page, "stub")
        compare(Destinations.tabOf("today").page, "today")
        compare(Destinations.tabOf("nowhere").id, "today")
    }

    function test_theme_owns_page_insets() {
        compare(Theme.pageMargin, 14)
        compare(Theme.pageInset, 20)
        compare(Theme.cueInset, 20)
        compare(Theme.polaroidWidthRatio, 0.835)
        compare(Theme.stampWidth, 132)
        compare(Theme.stampHeight, 80)
        compare(Theme.stampInnerInset, 10)
        compare(Theme.diaryRowHeight, 72)
        compare(Theme.diaryCriticalRowHeight, 98)
        compare(Theme.diaryHeadDateOnly, 34)
        compare(Theme.diaryHeadWithAshore, 52)
        compare(typeof Theme.phoneChrome, "boolean")
    }

    Component {
        id: frameComponent
        AppFrame {
            width: 400
            height: 700
        }
    }

    function findNamed(root, name) {
        if (!root)
            return null
        if (root.objectName === name)
            return root
        var kids = root.children
        for (var i = 0; i < kids.length; ++i) {
            var hit = findNamed(kids[i], name)
            if (hit)
                return hit
        }
        return null
    }

    function test_page_leaveby_opens_stack_not_ports() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "leaveby" })
        verify(f)
        compare(f.leaveByOpen, true)
        compare(f.destination, "today")
        compare(f.onDarkPage, true)
        verify(findNamed(f, "leaveByScreen"))
    }

    function test_page_ports_is_stub() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "ports" })
        verify(f)
        compare(f.leaveByOpen, false)
        compare(f.destination, "ports")
        compare(f.onDarkPage, false)
        compare(findNamed(f, "leaveByScreen"), null)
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

    function test_leaveby_card_uses_border_color() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "leaveby" })
        verify(f)
        waitForRendering(f)
        var card = findNamed(f, "leaveByCard")
        verify(card)
        compare(card.color.toString(), LeaveBy.borderColor.toString())
    }

    function test_today_cue_opens_leaveby() {
        // The cue hides on a sea day. Restore Halifax first.
        Today.selectLiveDay()
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        waitForRendering(f)
        compare(f.leaveByOpen, false)
        var cue = findNamed(f, "leaveByCue")
        verify(cue)
        verify(cue.width > 0)
        // Emit the tap signal. Offscreen mouse injection does not hit the cue.
        cue.clicked(null)
        compare(f.leaveByOpen, true)
        verify(findNamed(f, "leaveByScreen"))
    }

    // The row models are the only shape QML sees of the fixture lists, so the
    // probe proves the roles and the rows arrive, not only the object.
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
        // The ringed entry is row 3. QML never decides which row that is.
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

    // Concept E's palette must reach QML as Skin tokens, so no screen holds a hex.
    function test_programme_tokens_are_fixed() {
        Skin.setSkin("programme")
        compare(Skin.kraft.toString(), "#e8dcc6")
        compare(Skin.card.toString(), "#f2e9d6")
        compare(Skin.ink.toString(), "#2b2a26")
        compare(Skin.penRed.toString(), "#a3301e")
        compare(Skin.navy.toString(), "#1f3a5f")
    }

    function test_sheet_motion_tokens_are_tunable() {
        verify(Theme.sheetOpenDuration >= 220 && Theme.sheetOpenDuration <= 320)
        verify(Theme.sheetCloseDuration >= 220 && Theme.sheetCloseDuration <= 320)
        compare(Theme.sheetOpenEasing, Easing.OutCubic)
        compare(Theme.sheetCloseEasing, Easing.InCubic)
        verify(Theme.sheetFadeStart > 0 && Theme.sheetFadeStart < 1)
        compare(Theme.sheetScrimDuration, Theme.sheetOpenDuration)
        verify(Theme.scrim.a > 0 && Theme.scrim.a < 1)
    }

    function test_view_models_reach_qml() {
        compare(Today.fixtureBanner, "design fixture - not sync")
        verify(Today.occasions !== null)
        compare(occasionProbe.count, 5)
        compare(Today.dateLabel, "Monday, September 28")
        verify(Today.occasions !== null)
        compare(LeaveBy.leaveBy, "3:58")
        compare(LeaveBy.fixtureBanner, "design fixture - not sync")
    }
}
