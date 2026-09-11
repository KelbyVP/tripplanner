import QtQuick
import QtTest
import TripPlanner.Skin
import TripPlanner.Money

TestCase {
    name: "CashEnvelopeCard"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: cardComponent
        CashEnvelopeCard {
            width: 360
        }
    }

    function test_envelope_card_renders_and_expands() {
        var item = createTemporaryObject(cardComponent, this)
        verify(item)

        // Initial properties
        compare(item.currentIndex, 0)
        compare(item.expanded, false)

        // Toggle expansion
        item.expanded = true
        compare(item.expanded, true)

        // Verify activeWhyText toggle
        item.activeWhyText = "Test note"
        compare(item.activeWhyText, "Test note")
    }
}
