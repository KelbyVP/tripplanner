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

    function test_the_override_path_is_reachable_from_qml() {
        // The screen calls these two and nothing else. An unknown id is a
        // no-op, so this proves the seam without staging an index in QML.
        Screening.overrideHeldBack("nobody")
        Screening.undoOverride("nobody")
        compare(Screening.proposedCount, 0)
        compare(Screening.heldBackCount, 0)
    }
}
