pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import TripPlanner.Memories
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
        var library = findNamed(item, "memoriesLibraryLabel")
        verify(library)
        compare(library.text, Memories.libraryLabel)
    }

    function test_filter_row_sets_kind_filter() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        Memories.setKindFilter("")
        compare(Memories.kindFilter, "")
        var photo = findNamed(item, "memoriesFilterPhoto")
        verify(photo)
        photo.children[0].clicked(null)
        compare(Memories.kindFilter, "photo")
        Memories.setKindFilter("")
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
}
