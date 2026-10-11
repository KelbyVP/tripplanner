import QtQuick
import QtTest
import TripPlanner.Skin
import TripPlanner.Memories

TestCase {
    name: "VoyageStatsCard"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: cardComponent
        VoyageStatsCard {
            width: 360
        }
    }

    // `visible` is effective through the parent chain, so a TestCase child
    // always reads false. A shown Window is the seam real visibility resolves
    // — the same harness the memories screen tests use.
    Component {
        id: hostedCard
        Window {
            width: 400
            height: 700
            visible: true
            VoyageStatsCard {
                width: 360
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

    function test_card_creates_with_skin_background() {
        var card = createTemporaryObject(cardComponent, this)
        verify(card)
        compare(card.color, Skin.card)
        compare(card.border.color, Skin.rule)
    }

    function test_title_binds_to_memories_voyage_header() {
        var card = createTemporaryObject(cardComponent, this)
        verify(card)
        var title = findNamed(card, "voyageStatsTitle")
        verify(title)
        compare(title.text, Memories.voyageHeaderTitle)
        compare(Memories.voyageHeaderTitle, "Voyage Retrospective")
    }

    function test_metric_sailed_binds_to_viewmodel() {
        var card = createTemporaryObject(cardComponent, this)
        verify(card)
        var label = findNamed(card, "voyageStatsSailedLabel")
        var value = findNamed(card, "voyageStatsDistanceValue")
        verify(label)
        verify(value)
        compare(label.text, Memories.metricSailedLabel)
        compare(value.text, Memories.voyageDistanceLine)
    }

    function test_metric_countries_binds_to_viewmodel() {
        var card = createTemporaryObject(cardComponent, this)
        verify(card)
        var label = findNamed(card, "voyageStatsCountriesLabel")
        var value = findNamed(card, "voyageStatsCountriesValue")
        verify(label)
        verify(value)
        compare(label.text, Memories.metricCountriesLabel)
        compare(value.text, Memories.voyageCountriesLine)
    }

    function test_metric_days_binds_to_viewmodel() {
        var card = createTemporaryObject(cardComponent, this)
        verify(card)
        var label = findNamed(card, "voyageStatsDaysLabel")
        var value = findNamed(card, "voyageStatsDurationValue")
        verify(label)
        verify(value)
        compare(label.text, Memories.metricDaysLabel)
        compare(value.text, Memories.voyageDurationLine)
    }

    function test_metric_ports_binds_to_viewmodel() {
        var card = createTemporaryObject(cardComponent, this)
        verify(card)
        var label = findNamed(card, "voyageStatsPortsLabel")
        var value = findNamed(card, "voyageStatsPortSeaValue")
        verify(label)
        verify(value)
        compare(label.text, Memories.metricPortsLabel)
        compare(value.text, Memories.voyagePortSeaLine)
    }

    function test_span_line_binds_to_viewmodel() {
        var card = createTemporaryObject(cardComponent, this)
        verify(card)
        var span = findNamed(card, "voyageStatsSpan")
        verify(span)
        compare(span.text, Memories.voyageSpanLine)
    }

    function test_card_does_not_own_visibility() {
        var w = createTemporaryObject(hostedCard, this)
        verify(w)
        waitForRendering(w.contentItem)
        var card = w.contentItem.children[0]
        verify(card)
        // The card must not override visible itself; the screen owns that.
        compare(card.visible, true)
    }
}
