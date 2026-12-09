import QtQuick
import QtTest
import TripPlanner.Skin
import TripPlanner.InTown

TestCase {
    name: "InTownScreen"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: screen
        InTownScreen {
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

    SignalSpy {
        id: backSpy
        signalName: "backRequested"
    }

    function test_back_control_emits_back_requested() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        backSpy.target = item
        backSpy.clear()
        var backTap = findNamed(item, "intownBackTap")
        verify(backTap)
        backTap.clicked(null)
        compare(backSpy.count, 1)
    }

    function test_empty_plate_binds_in_town_empty_line() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(InTown.isEmpty, true)
        compare(InTown.emptyLine, "No plan for this place yet.")
        var empty = findNamed(item, "intownEmpty")
        verify(empty)
        compare(empty.text, InTown.emptyLine)
    }

    function test_interview_plates_come_from_the_pack() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        // K3: one question per plate, straight from the pack's 14.
        InTown.beginInterview()
        compare(InTown.interviewActive, true)
        compare(InTown.interviewQuestionCount, 14)
        verify(InTown.interviewPrompt.length > 0)
        compare(InTown.progressLine, "1 of 14")
        var chips = InTown.interviewChips
        verify(chips.length > 0)
        verify(chips[0].label.length > 0)
        // A closed list: what the pack refuses is never offered (K34).
        var offered = []
        for (var i = 0; i < chips.length; ++i)
            offered.push(chips[i].label)
        verify(offered.indexOf("casinos") < 0)
        InTown.finishInterview()
        compare(InTown.interviewActive, false)
    }

    function test_shortlist_cards_carry_finished_fields() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        InTown.beginInterview()
        InTown.finishInterview()
        InTown.openPlace("Halifax", "Canada", 990, 510)
        compare(InTown.shortlistReady, true)
        compare(InTown.placeHeading, "Halifax, Canada")
        var cards = InTown.cards
        compare(cards.length, 5)
        compare(cards[0].name, "Halifax Citadel")
        compare(cards[0].durationLine, "90 min")
        compare(cards[0].costLine, "15 CAD")
        // K35: a drawn plate carries a kind glyph.
        verify(cards[0].glyph === "A")
        verify(cards[3].glyph === "D")
        // K24 through the screen's ViewModel: tap cycles, second tap demotes.
        InTown.tapCard(cards[0].optionId)
        compare(InTown.rankFor(cards[0].optionId), 1)
        InTown.tapCard(cards[1].optionId)
        compare(InTown.rankFor(cards[1].optionId), 1)
        compare(InTown.rankFor(cards[0].optionId), 0)
    }

    function test_status_line_follows_k25() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        InTown.beginInterview()
        InTown.finishInterview()
        InTown.openPlace("Halifax", "Canada", 990, 510)
        compare(InTown.statusLine, "Your picks.")
        // K25: last-good + offline names the state.
        InTown.setOffline(true)
        compare(InTown.statusLine, "Your picks. Offline.")
        InTown.setOffline(false)
        compare(InTown.statusLine, "Your picks.")
        // A place the pack does not know never invents a shortlist (K15).
        InTown.openPlace("Nagasaki", "Japan", 990, 510)
        compare(InTown.shortlistReady, false)
    }
}
