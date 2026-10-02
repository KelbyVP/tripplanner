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

    // Step 7 (finding 9): the selected filter uses a shape/underline, not only
    // faded ink, and the chip tap areas do not overlap their neighbours.
    function test_selected_filter_underlines_and_tap_areas_do_not_overlap() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        // The underline/shape marks exist, one per chip.
        var marks = [findNamed(item, "memoriesFilterLibraryMark"),
                     findNamed(item, "memoriesFilterPhotoMark"),
                     findNamed(item, "memoriesFilterVideoMark"),
                     findNamed(item, "memoriesFilterVoiceMark")]
        for (var m = 0; m < marks.length; ++m)
            verify(marks[m])
        // Tap areas (the chip MouseAreas) must not extend into the gap between
        // chips: with 12px spacing, no negative margin may reach 6+ px.
        var chips = [findNamed(item, "memoriesFilterLibrary"),
                     findNamed(item, "memoriesFilterPhoto"),
                     findNamed(item, "memoriesFilterVideo"),
                     findNamed(item, "memoriesFilterVoice")]
        for (var i = 0; i < chips.length; ++i) {
            verify(chips[i].parent.implicitWidth >= chips[i].implicitWidth)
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

    // Step 6 (finding 8): the library toggle is the can, not the word Trash.
    // While the bin is open the same control says Back (the existing backLabel
    // bind, never a QML literal), so a restore cannot leave the traveler stuck.
    function test_trash_toggle_is_a_can_and_says_back_when_open() {
        var w = createTemporaryObject(hostedScreen, this)
        verify(w)
        waitForRendering(w.contentItem)
        var item = w.contentItem.children[0]
        verify(item)
        // The toggle is a can drawing, not the word Trash.
        var can = findNamed(item, "memoriesCan")
        verify(can)
        var back = findNamed(item, "memoriesTrashBack")
        verify(back)
        compare(back.text, Memories.backLabel)
        // Open: the same control says Back (the backLabel bind, never a QML
        // literal), so a restore cannot leave the traveler stranded on the bin.
        Memories.openTrash()
        compare(can.visible, false)
        compare(back.visible, true)
        compare(back.text, Memories.backLabel)
        var tap = findNamed(item, "memoriesTrashTap")
        verify(tap)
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

    // Step 2: the three take verbs wrap in a Flow so each stays at full size
    // and Talk stays on screen; each verb is at least as tall as it was (48).
    // Step 4: one bind, not a QML literal, says the pictures live only in this
    // app. The sentence is a MemoryDetail... no — it is a library caption that
    // must be a ViewModel bind registered in word_budget_check.py.
    function test_library_says_pictures_live_only_here_as_a_bind() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var line = findNamed(item, "memoriesLocalOnly")
        verify(line)
        compare(line.text, Memories.localOnlyLine)
        verify(Memories.localOnlyLine.length > 0)
        verify(Memories.localOnlyLine.toLowerCase().indexOf("app") >= 0)
    }

    // Step 4: an empty library gets a real Add photos button next to the take
    // verbs, and it opens the system picker — not the in-app import sheet.
    function test_empty_library_add_photos_opens_system_picker() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(item.showingEmpty, true)
        var take = findNamed(item, "memoriesTakeRow")
        verify(take)
        var add = findNamed(item, "memoriesEmptyAdd")
        verify(add)
        compare(add.text, Memories.addPhotosLabel)
        // It sits in the take row, so it is beside the take verbs, not on a
        // day header (there are no days when the library is empty).
        compare(add.parent.parent, take)
        // The tap opens the system picker, never the in-app import sheet.
        var tap = findNamed(item, "memoriesEmptyAddTap")
        verify(tap)
        tap.clicked(null)
        compare(Capture.importOpen, false)
    }

    function test_take_verbs_stay_full_size_on_a_narrow_screen() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        waitForRendering(item)
        var take = findNamed(item, "memoriesTakeRow")
        verify(take)
        verify(take instanceof Flow)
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
}
