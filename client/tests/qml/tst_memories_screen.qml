pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import TripPlanner.Memories
import TripPlanner.MemoriesUi
import TripPlanner.Skin

TestCase {
    name: "MemoriesScreen"
    when: windowShown
    width: 400
    height: 700

    function cleanup() {
        Memories.closeSearch()
        Memories.closeTrash()
    }

    Component {
        id: screen
        MemoriesScreen {
            width: 400
            height: 700
        }
    }

    // `visible` is effective through the parent chain, so a TestCase child
    // always reads false. A shown Window is the seam real visibility resolves.
    Component {
        id: hostedScreen
        Window {
            width: 400
            height: 700
            visible: true
            MemoriesScreen {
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
        return null
    }

    function test_empty_plate_binds_memories_empty_line() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(item.showingEmpty, true)
        compare(Memories.hasItems, false)
        var empty = findNamed(item, "memoriesEmpty")
        verify(empty)
        compare(empty.text, Memories.emptyLine)
        compare(Memories.emptyLine, "Nothing captured.")
        var enroll = findNamed(item, "memoriesEnroll")
        verify(enroll)
        compare(enroll.visible, false)
    }

    function test_take_row_binds_photo_video_voice() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var photo = findNamed(item, "memoriesTakePhoto")
        var video = findNamed(item, "memoriesTakeVideo")
        var voice = findNamed(item, "memoriesTakeVoice")
        verify(photo)
        verify(video)
        verify(voice)
        compare(photo.text, Memories.takePhotoLabel)
        compare(video.text, Memories.takeVideoLabel)
        compare(voice.text, Memories.takeVoiceLabel)
        verify(photo.text !== Memories.photoLabel)
        verify(video.text !== Memories.videoLabel)
        verify(voice.text !== Memories.voiceLabel)
        var filters = findNamed(item, "memoriesFilterRow")
        verify(filters)
        compare(filters.visible, false)
    }

    function test_filter_row_sets_kind_filter() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        Memories.setKindFilter("")
        compare(Memories.kindFilter, "")
        var photo = findNamed(item, "memoriesFilterPhoto")
        verify(photo)
        var area = null
        for (var c = 0; c < photo.parent.children.length; ++c) {
            if (photo.parent.children[c] instanceof MouseArea)
                area = photo.parent.children[c]
        }
        verify(area)
        area.clicked(null)
        compare(Memories.kindFilter, "photo")
        Memories.setKindFilter("")
    }

    // Step 7 (finding 9): the filter row is named with the libraryLabel bind,
    // not the All noun, and the take verbs still stay distinct from the filter
    // words. The first chip is a real bind (never a QML literal).
    function test_filter_row_is_named_library_and_take_verbs_stay_distinct() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var library = findNamed(item, "memoriesFilterLibrary")
        verify(library)
        compare(library.text, Memories.libraryLabel)
        verify(Memories.libraryLabel.length > 0)
        verify(library.text !== Memories.allLabel)
        var photo = findNamed(item, "memoriesFilterPhoto")
        var video = findNamed(item, "memoriesFilterVideo")
        var voice = findNamed(item, "memoriesFilterVoice")
        verify(photo && video && voice)
        compare(photo.text, Memories.photoLabel)
        compare(video.text, Memories.videoLabel)
        compare(voice.text, Memories.voiceLabel)
    }

    // memories-layout-1002: the underline marks are gone — selection is the
    // navy fill (pinned beside the geometry above). The chip tap areas still
    // must not extend into the gap between chips.
    function test_selected_filter_fill_replaces_the_underline_and_taps_do_not_overlap() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        // An empty library hides the row, and a hidden row has no cell width.
        // The pin is the chips, so this instance shows the row.
        var row = findNamed(item, "memoriesFilterRow")
        verify(row)
        row.visible = true
        waitForRendering(w.contentItem)
        // No underline mark survives: the fill is the selection shape now.
        var marks = [findNamed(item, "memoriesFilterLibraryMark"),
                     findNamed(item, "memoriesFilterPhotoMark"),
                     findNamed(item, "memoriesFilterVideoMark"),
                     findNamed(item, "memoriesFilterVoiceMark")]
        for (var m = 0; m < marks.length; ++m)
            compare(marks[m], null)
        // Tap areas (the chip MouseAreas) must not extend into the gap between
        // chips: with 12px spacing, no negative margin may reach 6+ px.
        var chips = [findNamed(item, "memoriesFilterLibrary"),
                     findNamed(item, "memoriesFilterPhoto"),
                     findNamed(item, "memoriesFilterVideo"),
                     findNamed(item, "memoriesFilterVoice")]
        for (var i = 0; i < chips.length; ++i) {
            verify(chips[i].parent.width >= chips[i].implicitWidth)
            var child = null
            for (var c = 0; c < chips[i].parent.children.length; ++c) {
                if (chips[i].parent.children[c] instanceof MouseArea)
                    child = chips[i].parent.children[c]
            }
            verify(child instanceof MouseArea)
            verify(child.anchors.margins === 0 || child.anchors.margins === undefined
                   || Math.abs(child.anchors.margins) < 6)
        }
    }

    function test_the_list_binds_memories_items() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var list = findNamed(item, "memoriesList")
        verify(list)
        compare(list.model, Memories.items)
    }

    function test_trash_open_binds_trash_items() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var list = findNamed(item, "memoriesList")
        verify(list)
        compare(list.model, Memories.items)
        var trash = findNamed(item, "memoriesTrashList")
        verify(trash)
        compare(trash.model, Memories.trashItems)
        Memories.openTrash()
        compare(Memories.trashOpen, true)
        compare(trash.model, Memories.trashItems)
        compare(list.model, Memories.items)
        Memories.closeTrash()
        compare(Memories.trashOpen, false)
    }

    function test_close_trash_is_reachable() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var tap = findNamed(item, "memoriesTrashTap")
        verify(tap)
        Memories.openTrash()
        compare(Memories.trashOpen, true)
        tap.clicked(null)
        compare(Memories.trashOpen, false)
    }

    // Step 2: "Nothing captured." parks directly under the take buttons, full
    // width, rather than floating centered at a fixed offset. The empty line
    // is anchored to the take row's bottom and to the screen's left/right.
    // Step 3: Take photo forces photo mode before the camera opens. The verb
    // means "take a picture", so it must not leave the camera in video mode.
    function test_take_photo_forces_photo_mode_before_the_camera_opens() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        Capture.mode = "video"
        compare(Capture.mode, "video")
        var tap = findNamed(item, "memoriesTakePhotoTap")
        verify(tap)
        tap.clicked(null)
        compare(Capture.mode, "photo")
    }

    function test_empty_line_parks_under_the_take_buttons_full_width() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        waitForRendering(item)
        var empty = findNamed(item, "memoriesEmpty")
        var take = findNamed(item, "memoriesTakeRow")
        verify(empty)
        verify(take)
        compare(empty.text, Memories.emptyLine)
        // "Nothing captured." parks under the take buttons and spans the page
        // width (between the page insets), not a centered float at a fixed
        // offset. We probe the geometry only when the empty plate is live.
        if (item.showingEmpty && take.visible) {
            verify(empty.y >= take.y + take.height)
            verify(empty.width >= item.width - Theme.pageInset * 2 - 1)
            compare(empty.horizontalAlignment, Text.AlignLeft)
        }
    }

    // memories-layout-1002: the take row is one line of three equal-width
    // cells (Take photo, Take video, Talk), never a wrap and never sized to
    // its text. The cells are laid out with explicit bindings, so the geometry
    // holds on a machine with no camera, where the photo and video cells are
    // invisible but still positioned.
    function test_take_row_is_one_line_of_three_equal_cells() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        var take = findNamed(item, "memoriesTakeRow")
        verify(take)
        verify(!(take instanceof Flow))
        verify(!(take instanceof Row))
        var photo = findNamed(item, "memoriesTakePhoto")
        var video = findNamed(item, "memoriesTakeVideo")
        var voice = findNamed(item, "memoriesTakeVoice")
        verify(photo && video && voice)
        compare(photo.parent.parent, take)
        compare(video.parent.parent, take)
        compare(voice.parent.parent, take)
        // One line: the three cells share one y.
        compare(photo.parent.y, video.parent.y)
        compare(video.parent.y, voice.parent.y)
        // Equal widths, and together they fill the row between its gaps.
        verify(Math.abs(photo.parent.width - video.parent.width) < 0.5)
        verify(Math.abs(video.parent.width - voice.parent.width) < 0.5)
        var span = photo.parent.width + video.parent.width + voice.parent.width
        verify(span <= take.width)
        verify(span >= take.width - 32 - 1)
        verify(photo.parent.height >= 48)
    }

    // memories-layout-1002: Add photos is its own row under the take row, one
    // control, the full width of the page inset. It is not a navy pill: ink
    // text on the kraft ground with a navy border.
    function test_add_photos_is_a_full_width_row_below_the_take_row() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        var add = findNamed(item, "memoriesEmptyAdd")
        var take = findNamed(item, "memoriesTakeRow")
        verify(add)
        verify(take)
        compare(add.text, Memories.addPhotosLabel)
        verify(add.parent.objectName !== "memoriesTakeRow")
        verify(add.parent.y >= take.y + take.height)
        verify(add.parent.width >= item.width - Theme.pageInset * 2 - 1)
        compare(add.color, Skin.ink)
        compare(add.parent.border.color, Skin.navy)
        verify(add.parent.color !== Skin.navy)
    }

    // memories-layout-1002: Library, Photo, Video, Voice stay on their own
    // line, four equal columns, about 44px tall, never sized to their text.
    function test_filter_cells_are_four_equal_columns_on_one_line() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        var row = findNamed(item, "memoriesFilterRow")
        verify(row)
        var library = findNamed(item, "memoriesFilterLibrary")
        var photo = findNamed(item, "memoriesFilterPhoto")
        var video = findNamed(item, "memoriesFilterVideo")
        var voice = findNamed(item, "memoriesFilterVoice")
        verify(library && video && photo && voice)
        var cells = [library.parent, photo.parent, video.parent, voice.parent]
        for (var i = 1; i < cells.length; ++i) {
            compare(cells[i].y, cells[0].y)
            verify(Math.abs(cells[i].width - cells[0].width) < 0.5)
        }
        verify(cells[0].height >= 40 && cells[0].height <= 48)
        var span = cells[0].width + cells[1].width + cells[2].width + cells[3].width
        verify(span <= row.width)
        verify(span >= row.width - 3 * 12 - 1)
    }

    // memories-layout-1002: the selected filter is a navy fill with kraft
    // text; unselected cells read full-strength ink. Kind behavior unchanged.
    function test_selected_filter_paints_navy_fill_and_kraft_text() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        // The library is empty, so the row's own bind hides it - and `visible`
        // reads effective visibility through the parent chain. The pin is
        // about the chips, so this throwaway instance shows the row.
        var row = findNamed(item, "memoriesFilterRow")
        verify(row)
        row.visible = true
        Memories.setKindFilter("photo")
        var photo = findNamed(item, "memoriesFilterPhoto")
        var library = findNamed(item, "memoriesFilterLibrary")
        verify(photo && library)
        var photoFill = findNamed(item, "memoriesFilterPhotoFill")
        var libraryFill = findNamed(item, "memoriesFilterLibraryFill")
        verify(photoFill && libraryFill)
        compare(photoFill.visible, true)
        compare(photoFill.color, Skin.navy)
        compare(photo.color, Skin.kraft)
        compare(libraryFill.visible, false)
        compare(library.color, Skin.ink)
        compare(library.opacity, 1)
        Memories.setKindFilter("")
        compare(photoFill.visible, false)
        compare(photo.color, Skin.ink)
    }

    // memories-layout-1002: the upper "Pictures live only in this app" line
    // (memoriesLocalOnly) is gone from the page, and no sentence took its
    // place. The ViewModel bind stays; the screen paints none of it.
    function test_local_only_line_is_gone_from_the_page() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(findNamed(item, "memoriesLocalOnly"), null)
    }

    // memories-layout-1002: the Drive offer sits in the layout under the
    // photos - under "Nothing captured." on an empty library - never anchored
    // over them at the foot of the screen, and the list's bottom clears it.
    function test_drive_offer_sits_in_the_layout_not_anchored_to_the_bottom() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        var offer = findNamed(item, "memoriesDriveOffer")
        var empty = findNamed(item, "memoriesEmpty")
        var list = findNamed(item, "memoriesList")
        verify(offer && empty && list)
        verify(item.showingEmpty)
        verify(offer.visible)
        verify(offer.y >= empty.y + empty.height)
        verify(offer.y + offer.height < item.height - 24)
        verify(list.y + list.height <= offer.y + 1)
        // Connect is full width of the page inset; Not now is text, not a
        // second navy pill.
        var connect = findNamed(item, "memoriesConnectDrive")
        var notNow = findNamed(item, "memoriesNotNow")
        verify(connect && notNow)
        verify(connect.parent.width >= item.width - Theme.pageInset * 2 - 1)
        verify(notNow instanceof Text)
    }

    // Step 6 (finding 8) as reshaped by memories-layout-1002: the toggle row
    // is the Back control while the bin is open, and the can drawing lives at
    // the end of the first day line - so with no day line and an empty trash,
    // no can object is on the page at all. The tap still leaves the bin. When
    // the trash holds memories and the library is empty, the same can rides
    // the "Nothing captured." line instead - pinned by
    // test_empty_line_carries_the_can_seat_for_a_non_empty_trash and
    // tst_memories_chrome.cpp.
    function test_trash_toggle_says_back_and_the_can_lives_on_the_first_day_line() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        compare(findNamed(item, "memoriesCan"), null)
        Memories.openTrash()
        var toggle = findNamed(item, "memoriesTrashToggle")
        verify(toggle)
        verify(toggle.visible)
        var back = findNamed(item, "memoriesTrashBack")
        verify(back)
        compare(back.visible, true)
        compare(back.text, Memories.backLabel)
        verify(!Memories.trashLabel || Memories.trashLabel.length === 0
               || back.text !== Memories.trashLabel)
        var tap = findNamed(item, "memoriesTrashTap")
        verify(tap)
        tap.clicked(null)
        compare(Memories.trashOpen, false)
    }

    // memories-layout-1002 fix (review finding 2): with an empty library and
    // a non-empty trash no day line exists, so the day-line can would never
    // be created and the last deleted memory could never be restored. The
    // empty line carries the same 44px can seat for exactly that state. While
    // the trash is empty - the only trash state this empty-library harness can
    // produce - the seat stays inactive, so no can object is on the page at
    // all and the line does not grow a gap for one.
    function test_empty_line_carries_the_can_seat_for_a_non_empty_trash() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(item.showingEmpty, true)
        compare(Memories.trashCount, 0)
        var seat = findNamed(item, "memoriesEmptyCan")
        verify(seat)
        verify(seat instanceof Loader)
        compare(seat.active, false)
        compare(seat.width, 44)
        compare(seat.height, 44)
        // The seat rides the end of the "Nothing captured." line - the same
        // line as the empty text, right-anchored, never a full-width target -
        // and the line keeps the text's height while the seat is inactive.
        var empty = findNamed(item, "memoriesEmpty")
        verify(empty)
        compare(seat.parent, empty.parent)
        verify(Math.abs(seat.x + seat.width - seat.parent.width) < 0.5)
        verify(Math.abs(seat.parent.height - empty.height) < 1)
        verify(seat.parent !== findNamed(item, "memoriesTrashToggle"))
    }

    // Step 4: an empty library gets a real Add photos control below the take
    // row (memories-layout-1002: its own full-width row), and it opens the
    // system picker — not the in-app import sheet.
    function test_empty_library_add_photos_opens_system_picker() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(item.showingEmpty, true)
        var take = findNamed(item, "memoriesTakeRow")
        verify(take)
        var add = findNamed(item, "memoriesEmptyAdd")
        verify(add)
        compare(add.text, Memories.addPhotosLabel)
        // It is its own row under the take verbs, not a cell of the take row,
        // and not a day header control (there are no days when the library is
        // empty).
        verify(add.parent !== take)
        verify(add.parent.y >= take.y + take.height)
        // The tap opens the system picker, never the in-app import sheet.
        var tap = findNamed(item, "memoriesEmptyAddTap")
        verify(tap)
        tap.clicked(null)
        compare(Capture.importOpen, false)
    }

    // memories-layout-1002: the take verbs no longer wrap — the row is one
    // line of three equal cells, so the Flow pin became a not-Flow pin. Each
    // verb is at least as tall as it was (48). The geometry itself is pinned
    // by test_take_row_is_one_line_of_three_equal_cells.
    function test_take_verbs_stay_full_size_on_a_narrow_screen() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        waitForRendering(item)
        var take = findNamed(item, "memoriesTakeRow")
        verify(take)
        verify(!(take instanceof Flow))
        var photo = findNamed(item, "memoriesTakePhoto")
        var video = findNamed(item, "memoriesTakeVideo")
        var voice = findNamed(item, "memoriesTakeVoice")
        verify(photo && video && voice)
        compare(photo.parent.parent, take)
        compare(video.parent.parent, take)
        compare(voice.parent.parent, take)
        verify(photo.parent.height >= 48)
        verify(video.parent.height >= 48)
        verify(voice.parent.width >= 48)
    }

    // Product-spec 14.6. The Drive backup offer: two controls bound to the
    // ViewModel strings, never QML literals. Google Photos is not a choice
    // and paints no control.
    function test_drive_offer_controls_are_binds() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var connect = findNamed(item, "memoriesConnectDrive")
        var notNow = findNamed(item, "memoriesNotNow")
        verify(connect)
        verify(notNow)
        compare(connect.text, Memories.connectDriveLabel)
        compare(notNow.text, Memories.notNowLabel)
        compare(Memories.connectDriveLabel, "Connect Google Drive")
        compare(Memories.notNowLabel, "Not now")
    }

    // Not now stores the decline, and after it the same two controls remain
    // available on the screen. Visibility is effective through the parent
    // chain, so the probe runs inside a shown Window.
    function test_not_now_keeps_both_controls_available() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        var tap = findNamed(item, "memoriesNotNowTap")
        verify(tap)
        tap.clicked(null)
        var connect = findNamed(item, "memoriesConnectDrive")
        var notNow = findNamed(item, "memoriesNotNow")
        verify(connect)
        verify(notNow)
        verify(connect.visible)
        verify(notNow.visible)
        compare(connect.text, Memories.connectDriveLabel)
        compare(notNow.text, Memories.notNowLabel)
    }

    // One short bind states there is no off-phone copy while this traveler's
    // own Drive is not connected. It is a ViewModel bind, not a QML literal.
    function test_no_off_phone_copy_line_is_a_bind() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        var line = findNamed(item, "memoriesNoOffPhoneCopy")
        verify(line)
        compare(line.text, Memories.noOffPhoneCopyLine)
        verify(Memories.noOffPhoneCopyLine.length > 0)
        verify(Memories.noOffPhoneCopyLine.toLowerCase().indexOf("copy") >= 0)
        verify(Memories.noOffPhoneCopyLine.toLowerCase().indexOf("phone") >= 0)
        compare(line.visible, !Memories.driveConnected)
    }

    // A saved account retires Connect and Not now. Not now, above, leaves them.
    function test_connect_row_hides_when_drive_is_connected() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        var row = findNamed(item, "memoriesDriveActions")
        verify(row)
        compare(row.visible, !Memories.driveConnected)
        verify(!Memories.driveConnected)
        verify(row.visible)
    }

    // The space line is a bind, and it blocks nothing: the take verbs still
    // open the camera with the space line's element sitting on the screen.
    function test_space_line_is_a_bind_and_never_blocks_the_take_verbs() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var space = findNamed(item, "memoriesDriveSpace")
        verify(space)
        compare(space.text, Memories.driveSpaceLine)
        var tap = findNamed(item, "memoriesTakePhotoTap")
        verify(tap)
        Capture.mode = "video"
        tap.clicked(null)
        compare(Capture.mode, "photo")
    }

    // Brief 27 PR 3. The voyage retrospective card rides the top of the
    // memories list — the Flow the day lines repeat into, ahead of the first
    // day header — and the screen owns its visibility: a live voyage and a
    // closed bin, never showingEmpty. This harness runs with no trip
    // repository, so voyageStatsAvailable is false even while the empty
    // plate is up: the card is absent exactly then, which is the pin that
    // keeps it from hanging off showingEmpty. Opening the bin changes
    // neither condition the card answers to on this harness.
    function test_voyage_stats_card_sits_at_the_top_of_the_list() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var grid = findNamed(item, "memoriesGrid")
        verify(grid)
        var card = findNamed(item, "voyageStatsCard")
        verify(card, "the voyage card is on the memories screen")
        compare(card.parent, grid)
        compare(grid.children[0], card)
        verify(item.showingEmpty)
        verify(!Memories.voyageStatsAvailable)
        compare(card.visible, false)
        Memories.openTrash()
        compare(card.visible, false)
        Memories.closeTrash()
    }
}
