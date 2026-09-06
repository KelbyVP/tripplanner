pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import TripPlanner.Screening
import TripPlanner.Skin

// Brief 19 PR 5, the ViewModel -> QML seam. The screen paints what Screening
// hands it and computes nothing. With no index installed - which is exactly
// what a QML engine gets on its own - both groups are empty and the page still
// has to be honest about why.
TestCase {
    name: "ScreeningScreen"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: screen
        ScreeningScreen {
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

    function test_two_groups_are_titled_and_empty() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(Screening.proposedCount, 0)
        compare(Screening.heldBackCount, 0)
        compare(item.showingEmpty, true)

        var proposedTitle = findNamed(item, "screeningProposedTitle")
        verify(proposedTitle)
        compare(proposedTitle.text, Screening.proposedTitle)
        compare(Screening.proposedTitle, "Proposed")

        var heldTitle = findNamed(item, "screeningHeldBackTitle")
        verify(heldTitle)
        compare(heldTitle.text, Screening.heldBackTitle)
        compare(Screening.heldBackTitle, "Held back")
    }

    function test_the_unready_page_states_its_reason_once() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        // K3 and K7: the null backend ships, so the page says so at the top and
        // no row repeats it.
        // `visible` reads the whole parent chain, and a TestCase's item is not
        // on screen, so it answers false here for every item on the page. The
        // half this seam owns is the text; that the line is empty once a model
        // is loaded is pinned in C++ (tst_screening_gallery).
        compare(Screening.ready, false)
        var banner = findNamed(item, "screeningNotReady")
        verify(banner)
        compare(banner.text, Screening.notReadyLine)
        verify(Screening.notReadyLine.length > 0)
    }

    function test_both_lists_bind_the_view_model_groups() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var proposed = findNamed(item, "screeningProposedList")
        verify(proposed)
        compare(proposed.model, Screening.proposed)
        compare(proposed.count, 0)
        var held = findNamed(item, "screeningHeldBackList")
        verify(held)
        compare(held.model, Screening.heldBack)
        compare(held.count, 0)
    }

    function test_empty_lines_come_from_the_view_model() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var proposedEmpty = findNamed(item, "screeningProposedEmpty")
        verify(proposedEmpty)
        compare(proposedEmpty.text, Screening.proposedEmptyLine)
        var heldEmpty = findNamed(item, "screeningHeldBackEmpty")
        verify(heldEmpty)
        compare(heldEmpty.text, Screening.heldBackEmptyLine)
    }

    // The gallery is one scrolling page, and nothing on it scrolls by itself.
    //
    // It was neither. The two groups were sized `Math.min(contentHeight,
    // screen.height / 3)` and `/ 2` inside a Column that filled the page, with
    // no Flickable anywhere: together with the titles they overrun the viewport
    // on any real set, and the proposed list was `interactive: false` on top of
    // being clipped - so from the sixth proposed photograph on there was no
    // gesture, and no scrollbar, that could bring it into view. On the one
    // screen whose entire job is to show the traveler what the app is about to
    // share, part of the set could not be seen at all.
    //
    // TodayScreen.qml states the shape this now follows: "One flickable for the
    // whole page, so nothing nests and nothing clips."
    function test_the_page_scrolls_as_one_surface() {
        // 120 px is shorter than the fixed chrome - back, title, two group
        // titles, two empty lines - so the page overflows with no items at all
        // and this case cannot pass vacuously.
        var item = createTemporaryObject(screen, this, { width: 400, height: 120 })
        verify(item)
        var page = findNamed(item, "screeningPage")
        verify(page)
        verify(page.interactive)
        verify(page.contentHeight > page.height)
    }

    function test_no_list_on_the_page_flicks_by_itself() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var proposed = findNamed(item, "screeningProposedList")
        verify(proposed)
        compare(proposed.interactive, false)
        compare(proposed.height, proposed.contentHeight)
        var held = findNamed(item, "screeningHeldBackList")
        verify(held)
        compare(held.interactive, false)
        compare(held.height, held.contentHeight)
    }

    Component {
        id: sizedToContent
        ListView {
            width: 200
            height: contentHeight
            interactive: false
            model: 20
            delegate: Item { height: 30; width: 200 }
        }
    }

    // The idiom the two groups now stand on, measured rather than assumed. A
    // ListView creates delegates for its viewport, so `height: contentHeight`
    // has an obvious way to fail: start at zero height, create nothing, leave
    // contentHeight at zero, and stay collapsed forever - which would hide the
    // whole set instead of the tail of it. If Qt ever behaves that way, this
    // fails here rather than on a traveler's phone, and the two groups become
    // a Column of a Repeater.
    function test_a_list_sized_to_its_content_reaches_full_height() {
        var list = createTemporaryObject(sizedToContent, this)
        verify(list)
        tryCompare(list, "contentHeight", 600)
        compare(list.height, 600)
    }

    function test_the_override_path_is_reachable_from_qml() {
        // The screen calls these two and nothing else. An unknown id is a
        // no-op, so this proves the seam without staging an index in QML.
        Screening.overrideHeldBack("nobody")
        Screening.undoOverride("nobody")
        compare(Screening.proposedCount, 0)
        compare(Screening.heldBackCount, 0)
    }
}
