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
    }

    function test_enroll_opens_search() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var tap = findNamed(item, "memoriesEnrollTap")
        verify(tap)
        compare(Memories.searchOpen, false)
        tap.clicked(null)
        compare(Memories.searchOpen, true)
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
        Memories.openTrash()
        compare(list.model, Memories.trashItems)
        Memories.closeTrash()
        compare(list.model, Memories.items)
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
