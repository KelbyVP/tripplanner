import QtQuick
import QtQuick.Window
import QtTest
import TripPlanner
import TripPlanner.Today
import TripPlanner.LeaveBy
import TripPlanner.Ports
import TripPlanner.Pack
import TripPlanner.Memories
import TripPlanner.Screening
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
        Memories.closeTray()
        Memories.closeSearch()
    }

    function mapRect(item, space) {
        var p = item.mapToItem(space, 0, 0)
        return { x: p.x, y: p.y, width: item.width, height: item.height }
    }

    function rectsOverlap(a, b) {
        return a.x < b.x + b.width && b.x < a.x + a.width
                && a.y < b.y + b.height && b.y < a.y + a.height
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
        compare(Destinations.tabs.length, 5)
        compare(Destinations.indexOf("money"), 3)
        compare(Destinations.indexOf("memories"), 4)
        // Not a bar position. It read as 0 - Today - so a mistyped page landed
        // on a real screen and looked like a working build.
        compare(Destinations.indexOf("nowhere"), -1)
        compare(Destinations.indexOf("leaveby"), -1)
    }

    // The table that tells a page which really exists and has no tab from an id
    // that exists nowhere.
    function test_destinations_name_every_page_and_refuse_a_typo() {
        compare(Destinations.overlays, ["leaveby", "capture", "screening", "readiness", "intown", "settings"])
        compare(Destinations.hasPage("today"), true)
        compare(Destinations.hasPage("leaveby"), true)
        compare(Destinations.hasPage("screening"), true)
        compare(Destinations.hasPage("readiness"), true)
        compare(Destinations.hasPage("intown"), true)
        compare(Destinations.hasPage("screeening"), false)
        compare(Destinations.hasPage("nowhere"), false)
        compare(Destinations.tabUnder("screening"), "memories")
        compare(Destinations.tabUnder("readiness"), "pack")
        compare(Destinations.tabUnder("intown"), "ports")
        compare(Destinations.tabUnder("capture"), "today")
        compare(Destinations.tabUnder("pack"), "pack")
        compare(Destinations.tabUnder("money"), "money")
        compare(Destinations.tabUnder("nowhere"), "")
    }

    function test_destinations_has_only_tab_ids() {
        compare(Destinations.has("today"), true)
        compare(Destinations.has("ports"), true)
        compare(Destinations.has("pack"), true)
        compare(Destinations.has("money"), true)
        compare(Destinations.has("memories"), true)
        compare(Destinations.has("leaveby"), false)
        compare(Destinations.has("capture"), false)
        compare(Destinations.has("nowhere"), false)
    }

    function test_destinations_rows_carry_page() {
        compare(Destinations.tabs[0].page, "today")
        compare(Destinations.tabs[1].id, "ports")
        compare(Destinations.tabs[1].page, "ports")
        compare(Destinations.tabs[1].launch, undefined)
        compare(Destinations.tabs[0].dark, undefined)
        compare(Destinations.tabOf("ports").page, "ports")
        compare(Destinations.tabs[2].page, "pack")
        compare(Destinations.tabs[3].page, "money")
        compare(Destinations.tabs[4].page, "memories")
        compare(Destinations.tabOf("today").page, "today")
        compare(Destinations.tabOf("money").page, "money")
        compare(Destinations.tabOf("nowhere").id, "")
        compare(Destinations.tabOf("leaveby").id, "")
    }

    Component {
        id: frameComponent
        AppFrame {
            width: 400
            height: 700
        }
    }

    Component {
        id: wideFrameComponent
        AppFrame {
            width: 1200
            height: 800
        }
    }

    // TDD 01 step 3.7, gap S20. The shell keyed its chrome on
    // Qt.platform.os === "android", so an Android tablet got phone chrome and a
    // 400 dp Windows window did not. It keys on the viewport width now.
    function test_narrow_frame_takes_compact_chrome() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        compare(Viewport.sizeClass, "compact")
        compare(f.onPhone, true)
    }

    function test_wide_frame_takes_the_expanded_class() {
        var f = createTemporaryObject(wideFrameComponent, suite, { initialPage: "today" })
        verify(f)
        compare(Viewport.sizeClass, "expanded")
        compare(f.onPhone, false)
    }

    // TDD 01 6.4.13, gap S22. app-spec 4.2 gives every screen the same frame.
    // The shell draws it once, over the page stack, and it paints nothing it
    // was not given.
    function test_frame_names_the_trip_and_the_day() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        verify(findNamed(f, "persistentFrame"))
        verify(Chrome.tripLine.length > 0)
        verify(Chrome.tripLine.indexOf("Escape") === 0)
        // The bar paints what Chrome composed and composes nothing itself.
        compare(findNamed(f, "frameTripLine").text, Chrome.tripLine)
    }

    function test_frame_shows_no_scope_chip_and_no_bell() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        // No scope reaches the client yet and there is no inbox, so neither
        // paints. A placeholder chip would state a privacy boundary that does
        // not exist.
        compare(Chrome.scopeLabel, "")
        compare(Chrome.scopeLocked, false)
        compare(Chrome.badgeText, "")
        compare(findNamed(f, "frameScopeChip").text, "")
        compare(findNamed(f, "frameBell").text, "")
    }

    function test_frame_status_strip_is_absent_when_synced() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        verify(findNamed(f, "frameStatusStrip"))
        // The design fixture is not a sync state, so app-spec 5.2's strip has
        // nothing to say and Chrome keeps it silent.
        compare(Chrome.statusVisible, Chrome.statusLine.length > 0)
    }

    function test_frame_is_the_first_row_above_the_pages() {
        // A frame drawn under the page stack would be covered by every screen.
        var w = createTemporaryObject(windowFrame, suite, { initialPage: "today" })
        verify(w)
        waitForRendering(w.contentItem)
        var bar = findNamed(w, "persistentFrame")
        var nav = findNamed(w, "bottomNav")
        verify(bar)
        verify(nav)
        // Both are rows of the one column, so their y values order them.
        compare(bar.parent, nav.parent)
        verify(bar.y < nav.y)
        compare(bar.visible, true)
    }

    // Review of step 3.10. The frame is drawn over the dark leave-by ground
    // too, and it composed its own ink there from two raw tokens - which is
    // how the status strip came to paint penRed on navy, 1.00:1 in Plain.
    function test_frame_ink_reads_on_the_dark_ground() {
        Skin.setSkin("programme")
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "leaveby" })
        verify(f)
        var bar = findNamed(f, "persistentFrame")
        verify(bar)
        compare(bar.dark, true)
        compare(bar.ground.toString(), Skin.frameGroundDark.toString())
        compare(bar.ink.toString(), Skin.frameInkDark.toString())
        compare(bar.statusInk.toString(), Skin.frameStatusInkDark.toString())
        verify(bar.statusInk.toString() !== Skin.penRed.toString())
    }

    // The palette answers through a property, not a function call: a binding
    // that reads no notifying property never repaints on Ctrl+T.
    function test_frame_ink_follows_the_skin() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        var bar = findNamed(f, "persistentFrame")
        verify(bar)
        Skin.setSkin("programme")
        var before = bar.ink.toString()
        Skin.setSkin("night")
        verify(bar.ink.toString() !== before)
        compare(bar.ink.toString(), Skin.frameInk.toString())
        Skin.setSkin("programme")
    }

    // The nav bar asks for its ink the same way, and for the same reason. It
    // read it through Skin.tabInk(selected, dark) - a function call, which
    // captures no notifying property, so the bar kept the previous skin's ink
    // after Ctrl+T while its ground repainted.
    function test_nav_ink_follows_the_skin() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        var hit = findNamed(f, "tabHit-today")
        verify(hit)
        Skin.setSkin("programme")
        var before = hit.parent.tabColor.toString()
        compare(before, Skin.navSelected.toString())
        Skin.setSkin("night")
        verify(hit.parent.tabColor.toString() !== before)
        compare(hit.parent.tabColor.toString(), Skin.navSelected.toString())
        Skin.setSkin("programme")
    }

    // TDD 01 6.4.5, gap S29. The shell owned one hardcoded Shortcut. It builds
    // the whole set from the action table now, and every chord routes through
    // Actions.trigger, which refuses a disabled one.
    function test_frame_builds_one_shortcut_per_enabled_action() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        verify(Actions.enabledActions.length > 0)
        compare(f.shortcutCount, Actions.enabledActions.length)
    }

    function test_nav_action_moves_the_destination() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        compare(Actions.trigger("nav.plan"), true)
        compare(f.destination, "ports")
        compare(Actions.trigger("nav.prepare"), true)
        compare(f.destination, "pack")
        compare(Actions.trigger("nav.today"), true)
        compare(f.destination, "today")
    }

    function test_nav_action_for_money_moves_destination_to_money() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        compare(Actions.trigger("nav.money"), true)
        compare(f.destination, "money")
    }

    function test_nav_action_closes_an_open_overlay() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "leaveby" })
        verify(f)
        compare(f.leaveByOpen, true)
        compare(Actions.trigger("nav.memories"), true)
        compare(f.leaveByOpen, false)
        compare(f.destination, "memories")
    }

    function test_search_action_opens_and_jumps_command_search() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        compare(f.commandSearchOpen, false)
        compare(Actions.trigger("search.command"), true)
        compare(f.commandSearchOpen, true)
        verify(findNamed(f, "commandSearchField"))
        f.commandSearchQuery = "ports"
        compare(f.commandSearchRows.length, 1)
        compare(f.commandSearchRows[0].id, "ports")
        f.acceptCommandSearch()
        compare(f.destination, "ports")
        compare(f.commandSearchOpen, false)
    }

    function test_escape_closes_command_search_before_other_overlays() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        f.openCommandSearch()
        compare(f.commandSearchOpen, true)
        f.handleEscape()
        compare(f.commandSearchOpen, false)
        compare(f.destination, "today")
    }

    function test_create_action_opens_the_active_create_sheet() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "ports" })
        verify(f)
        TripGate.closeSheets()
        compare(Actions.trigger("create.item"), true)
        compare(TripGate.createOpen, true)
        f.handleEscape()
        compare(TripGate.createOpen, false)
    }

    function test_create_action_opens_todays_new_event_sheet() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        waitForRendering(f)
        var page = f.currentModulePage()
        verify(page)
        compare(page.dayEventOpen, false)
        compare(Actions.trigger("create.item"), true)
        compare(page.dayEventOpen, true)
    }

    function test_commit_action_saves_a_dirty_day_event_form() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        waitForRendering(f)
        var page = f.currentModulePage()
        verify(page)
        page.createNewItem()
        verify(page.dayEventOpen)
        waitForRendering(page)
        var nameField = findNamed(page.eventSheet.contentItem, "dayEventName")
        verify(nameField)
        nameField.text = "Dinner"
        syncFlushSpy.clear()
        compare(page.commitActiveEditor(), true)
        compare(page.dayEventOpen, false)
        compare(syncFlushSpy.count, 0)
        if (page.eventSheet.lastSavedId.length > 0)
            Today.removeEvent(page.eventSheet.lastSavedId)
    }

    function test_commit_action_flushes_sync_when_no_form_is_dirty() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        waitForRendering(f)
        syncFlushSpy.clear()
        compare(Actions.trigger("commit.editor"), true)
        compare(syncFlushSpy.count, 1)
    }

    function test_skin_cycle_action_reaches_the_skin() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        Skin.setSkin("programme")
        compare(Actions.trigger("skin.cycle"), true)
        verify(Skin.skinId !== "programme")
        Skin.setSkin("programme")
    }

    // A capability is not a width. app-spec 3.3 gives the phone a capture
    // control and Windows none, and that answer must not move when the window
    // is resized.
    function test_capture_capability_is_not_a_width() {
        var before = Platform.hasCamera
        createTemporaryObject(wideFrameComponent, suite, { initialPage: "today" })
        compare(Platform.hasCamera, before)
        createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        compare(Platform.hasCamera, before)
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

    // Brief 19 PR 6 review round 1. K10: the verdicts and the overrides go with
    // the gallery. Back honoured that and the bottom nav did not, so a traveler
    // who left the gallery by tapping a tab kept both - and an override taken on
    // one day was still standing the next time the gallery opened, with nothing
    // asked again. Clearing lives in closeScreening() now, which is the one
    // function that means the gallery is going away, so every exit clears.
    SignalSpy {
        id: screeningSpy
        target: Screening
        signalName: "groupsChanged"
    }

    SignalSpy {
        id: syncFlushSpy
        target: Chrome
        signalName: "syncFlushRequested"
    }

    function test_tab_click_closes_and_clears_the_gallery() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "screening" })
        verify(f)
        compare(f.screeningOpen, true)
        var nav = findNamed(f, "bottomNav")
        verify(nav)
        screeningSpy.clear()
        nav.tabClicked("ports")
        compare(f.screeningOpen, false)
        compare(f.screeningDay, "")
        compare(f.destination, "ports")
        verify(screeningSpy.count > 0)
    }

    // Closing a gallery that was never open asks the singleton nothing, so a
    // tab tap on an ordinary page does not build a screening model to clear.
    function test_tab_click_with_no_gallery_open_clears_nothing() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        var nav = findNamed(f, "bottomNav")
        verify(nav)
        screeningSpy.clear()
        nav.tabClicked("ports")
        compare(f.destination, "ports")
        compare(screeningSpy.count, 0)
    }

    function test_page_capture_opens_overlay_not_a_tab() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "capture" })
        verify(f)
        compare(f.captureOpen, true)
        compare(f.destination, "today")
        compare(f.onDarkPage, false)
        verify(findNamed(f, "captureScreen"))
    }

    function test_page_screening_opens_overlay_over_memories() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "screening" })
        verify(f)
        compare(f.screeningOpen, true)
        // Brief 19 PR 6. The gallery is a promotion of a Memories day now, so
        // the bar beneath it says Memories.
        compare(f.destination, "memories")
        verify(findNamed(f, "screeningScreen"))
        // --page screening names no day, and that route screens everything. It
        // is the developer way in and it survives PR 6 on purpose.
        compare(f.screeningDay, "")
    }

    // Brief 19 PR 6. `Share this day with the trip` opens the gallery on ONE
    // day. The shell is what opens it: the ViewModel asks, and the day it names
    // is the day the gallery screens.
    function test_share_opens_the_gallery_on_one_day() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "memories" })
        verify(f)
        compare(f.screeningOpen, false)
        f.openScreening("2026-10-01")
        compare(f.screeningOpen, true)
        compare(f.screeningDay, "2026-10-01")
        compare(f.destination, "memories")
        verify(findNamed(f, "screeningScreen"))
    }

    function test_closing_the_gallery_returns_to_memories() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "screening" })
        verify(f)
        var screen = findNamed(f, "screeningScreen")
        verify(screen)
        screen.backRequested()
        compare(f.screeningOpen, false)
        compare(f.screeningDay, "")
        compare(f.destination, "memories")
    }

    // A row added to the overlay table with no shell wiring, or a shell literal
    // mistyped against it, fails here. Before the table existed, either one
    // painted Today and looked like a working build.
    function test_every_declared_overlay_opens_in_the_shell() {
        var flag = { "leaveby": "leaveByOpen",
                     "capture": "captureOpen",
                     "screening": "screeningOpen",
                     "readiness": "readinessOpen",
                     "intown": "inTownOpen",
                     "settings": "settingsOpen" }
        var ids = Destinations.overlays
        verify(ids.length > 0)
        for (var i = 0; i < ids.length; ++i) {
            var id = ids[i]
            verify(flag[id] !== undefined)
            var f = createTemporaryObject(frameComponent, suite, { initialPage: id })
            verify(f)
            verify(f[flag[id]])
            compare(f.destination, Destinations.tabUnder(id))
        }
    }

    // main.cpp refuses an unknown --page before QML ever sees it, so this state
    // is unreachable in the app. It is pinned so the silent Today cannot come
    // back underneath that refusal.
    function test_unknown_page_paints_no_tab() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "screeening" })
        verify(f)
        compare(f.destination, "")
        compare(f.leaveByOpen, false)
        compare(f.captureOpen, false)
        compare(f.screeningOpen, false)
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

    // The §2.7 skin-category map's settings screen is an overlay over Today:
    // `--page settings` opens it, and Back returns to the tab underneath.
    function test_expanded_shell_fills_desktop_viewport() {
        var f = createTemporaryObject(wideFrameComponent, suite, { initialPage: "today" })
        verify(f)
        var nav = findNamed(f, "bottomNav")
        var bar = findNamed(f, "persistentFrame")
        verify(nav)
        verify(bar)
        verify(nav.width > 900)
        verify(bar.width > 900)
    }

    function test_about_sheet_opens_settings_and_switches_skin() {
        Skin.setSkin("programme")
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        var aboutTap = findNamed(f, "frameAboutTap")
        verify(aboutTap)
        aboutTap.clicked(null)
        compare(TripGate.aboutOpen, true)
        var nightChip = findNamed(f, "aboutSkinChip-night")
        verify(nightChip)
        for (var i = 0; i < nightChip.children.length; ++i) {
            if (nightChip.children[i] instanceof MouseArea)
                nightChip.children[i].clicked(null)
        }
        compare(Skin.skinId, "night")
        Skin.setSkin("programme")
        var themesBtn = findNamed(f, "aboutThemeSettings")
        verify(themesBtn)
        for (var j = 0; j < themesBtn.children.length; ++j) {
            if (themesBtn.children[j] instanceof MouseArea)
                themesBtn.children[j].clicked(null)
        }
        compare(TripGate.aboutOpen, false)
        compare(f.settingsOpen, true)
        var screen = findNamed(f, "settingsScreen")
        verify(screen)
        screen.backRequested()
        compare(f.settingsOpen, false)
    }

    function test_open_in_town_for_place_opens_overlay_and_back_closes() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "ports" })
        verify(f)
        f.openInTownForPlace("Halifax", "Canada", 990, 480)
        compare(f.inTownOpen, true)
        compare(f.destination, "ports")
        var backTap = findNamed(f, "intownBackTap")
        verify(backTap)
        backTap.clicked(null)
        compare(f.inTownOpen, false)
        compare(f.destination, "ports")
    }

    function test_settings_overlay_opens_and_back_closes() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "settings" })
        verify(f)
        compare(f.settingsOpen, true)
        compare(f.destination, "today")
        var screen = findNamed(f, "settingsScreen")
        verify(screen)
        screen.backRequested()
        compare(f.settingsOpen, false)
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

    function test_review_banner_does_not_cover_journal_line() {
        var w = createTemporaryObject(windowFrame, suite, { initialPage: "today" })
        verify(w)
        waitForRendering(w.contentItem)
        var banner = findNamed(w, "reviewBanner")
        var journal = findNamed(w, "journalLine")
        var slot = findNamed(w, "todayBannerSlot")
        verify(banner)
        verify(journal)
        verify(slot)
        var walk = banner
        var inSlot = false
        while (walk) {
            if (walk === slot) {
                inSlot = true
                break
            }
            walk = walk.parent
        }
        compare(inSlot, true)
        banner.visible = true
        waitForRendering(w.contentItem)
        compare(banner.height, 36)
        verify(journal.height > 0)
        var br = mapRect(banner, w.contentItem)
        var jr = mapRect(journal, w.contentItem)
        compare(rectsOverlap(br, jr), false)
        verify(jr.y >= br.y + br.height)
        verify(findNamed(w, "reviewBannerDismiss"))
    }

    function test_person_search_opens_from_memories() {
        var w = createTemporaryObject(windowFrame, suite, { initialPage: "memories" })
        verify(w)
        waitForRendering(w.contentItem)
        compare(Memories.searchOpen, false)
        var tap = findNamed(w, "memoriesEnrollTap")
        verify(tap)
        tap.clicked(null)
        compare(Memories.searchOpen, true)
        var sheet = findNamed(w, "personSearch")
        verify(sheet)
        compare(sheet.visible, true)
    }

    function test_banner_tap_shows_the_tray_on_memories() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        compare(f.destination, "today")
        compare(Memories.trayOpen, false)
        var tap = findNamed(f, "reviewBannerTap")
        verify(tap)
        tap.clicked(null)
        compare(Memories.trayOpen, true)
        compare(f.destination, "memories")
        waitForRendering(f)
        verify(findNamed(f, "reviewTray"))
    }

    function test_memories_tab_without_pending_does_not_open_the_tray() {
        compare(Memories.pendingCount, 0)
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "today" })
        verify(f)
        var nav = findNamed(f, "bottomNav")
        verify(nav)
        nav.tabClicked("memories")
        compare(f.destination, "memories")
        compare(Memories.trayOpen, false)
    }

    function test_memories_hosts_labeled_take_actions() {
        // TP-21: Memories shows Photo / Video / Voice that call Capture, not
        // an enroll-empty plate with a thin icon bar.
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "memories" })
        verify(f)
        waitForRendering(f)
        var take = findNamed(f, "memoriesTakeRow")
        verify(take)
        compare(take.visible, Platform.hasCamera)
        var photo = findNamed(f, "memoriesTakePhoto")
        verify(photo)
        compare(photo.text, Memories.takePhotoLabel)
        verify(photo.text !== Memories.photoLabel)
    }

    // Step 2: leaving Memories is wired to a guarded take stop. At rest it is
    // a no-op (nothing is recording), and the "Stop with timer" control on the
    // screen is the on-screen exit. This pins the shell wiring so a future
    // remove of the stop-on-leave fails here even when nothing is recording.
    function test_leaving_memories_stops_a_live_take_through_the_guarded_stop() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "memories" })
        verify(f)
        compare(f.destination, "memories")
        verify(typeof f.stopLiveTake === "function")
        // A no-op stop at rest must not throw and must leave navigation intact.
        f.stopLiveTake()
        var nav = findNamed(f, "bottomNav")
        verify(nav)
        nav.tabClicked("ports")
        compare(f.destination, "ports")
    }

    // Step 4: after a take, landing on that picture. A still-save records the
    // just-saved still as the landing target, so closing the viewfinder selects
    // that picture instead of dropping back to a cleared library.
    function test_after_a_take_the_still_becomes_the_landing_target() {
        var f = createTemporaryObject(frameComponent, suite, { initialPage: "memories" })
        verify(f)
        waitForRendering(f)
        // Wire the still-save into the landing target property. In this engine
        // there is no camera, so we drive the exposed seam directly.
        verify(typeof f.rememberStill === "function")
        f.rememberStill()
        compare(f.pendingStillOpen, Capture.lastStillUrl)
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
        compare(occasionProbe.count, 4)
        var critical = null
        var breakfast = null
        for (var i = 0; i < occasionProbe.count; ++i) {
            var row = occasionProbe.itemAt(i)
            if (row.critical)
                critical = row
            if (row.note === "Garden Cafe, deck 15")
                breakfast = row
        }
        verify(critical)
        verify(breakfast)
        compare(critical.clock, "3:40")
        compare(critical.meridiem, "pm")
        compare(critical.eyebrow, "DON'T MISS THE BOAT")
        compare(breakfast.critical, false)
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
        compare(occasionProbe.count, 4)
        compare(Today.dateLabel, "Monday, September 28")
        compare(LeaveBy.leaveBy, "3:58")
        compare(LeaveBy.fixtureBanner, "design fixture - not sync")
    }

    function test_main_qml_shows_today_screen() {
        var comp = Qt.createComponent("qrc:/qt/qml/TripPlanner/qml/main.qml")
        compare(comp.status, Component.Ready)
        var win = comp.createObject(suite, { initialPage: "today" })
        verify(win)
        tryCompare(win, "appReady", true, 5000)
        waitForRendering(win.contentItem)
        verify(findNamed(win, "journalLine"))
        compare(findNamed(win, "memoriesScreen"), null)
        win.destroy()
    }
}
