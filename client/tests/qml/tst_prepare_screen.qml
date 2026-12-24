pragma ComponentBehavior: Bound
import QtQuick
import QtQml.Models
import QtQuick.Window
import QtTest
import TripPlanner.Pack
import TripPlanner.Prepare
import TripPlanner.Skin

TestCase {
    name: "PrepareScreen"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: screen
        PrepareScreen {
            width: 400
            height: 700
        }
    }

    // `visible` is effective through the parent chain, so a TestCase child
    // always reads false (tst_capture_screen's note). A shown Window is the
    // seam the visibility binds actually paint on.
    Component {
        id: hosted
        Window {
            width: 400
            height: 700
            visible: true
            PrepareScreen {
                anchors.fill: parent
            }
        }
    }

    ListModel {
        id: entryFixture
        ListElement {
            country: "Multiple"
            requirementType: "Passport"
            status: "valid"
            details: "Passport must be valid until 2027-04-12"
            chip: "6-month rule"
        }
        ListElement {
            country: "Canada"
            requirementType: "Visa/ETA"
            status: "exempt"
            details: "US citizens are exempt from Canada eTA."
            chip: "eTA exempt"
        }
        ListElement {
            country: "Spain"
            requirementType: "Visa/ETA"
            status: "action_needed"
            details: "Schengen area. Check 90/180 rule and ETIAS (if applicable)."
            chip: "90/180 rule"
        }
    }

    ListModel {
        id: portFixture
        ListElement {
            portName: "Halifax"
            country: "Canada"
        }
        ListElement {
            portName: "Barcelona"
            country: "Spain"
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

    function openHosted() {
        var w = createTemporaryObject(hosted, this)
        verify(w)
        waitForRendering(w.contentItem)
        return w
    }

    function test_pack_is_the_default_sub_tab() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        compare(item.activeSubTab, "pack")
        var pack = findNamed(item, "packScreen")
        verify(pack)
        verify(pack.visible)
    }

    function test_empty_plate_binds_prepare_empty_line() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        item.activeSubTab = "readiness"
        var empty = findNamed(item, "readinessEmpty")
        verify(empty)
        compare(empty.visible, true)
        compare(empty.text, Prepare.emptyLine)
    }

    function test_segmented_switch_toggles_readiness() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        var tab = findNamed(item, "readinessTabBtn")
        verify(tab)
        mouseClick(tab, tab.width / 2, tab.height / 2)
        compare(item.activeSubTab, "readiness")
        var pack = findNamed(item, "packScreen")
        verify(!pack.visible)
        var back = findNamed(item, "packTabBtn")
        verify(back)
        mouseClick(back, back.width / 2, back.height / 2)
        compare(item.activeSubTab, "pack")
        verify(pack.visible)
    }

    function test_tasks_health_and_wardrobe_sub_tabs() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)

        var tasksBtn = findNamed(item, "tasksTabBtn")
        verify(tasksBtn)
        mouseClick(tasksBtn, tasksBtn.width / 2, tasksBtn.height / 2)
        compare(item.activeSubTab, "tasks")
        verify(findNamed(item, "tasksVaultPanel").visible)

        var healthBtn = findNamed(item, "healthTabBtn")
        verify(healthBtn)
        mouseClick(healthBtn, healthBtn.width / 2, healthBtn.height / 2)
        compare(item.activeSubTab, "health")
        verify(findNamed(item, "healthMedPanel").visible)
        compare(findNamed(item, "medPrescriberBanner").text,
                "Confirm any change with your prescriber.")

        var wardrobeBtn = findNamed(item, "wardrobeTabBtn")
        verify(wardrobeBtn)
        mouseClick(wardrobeBtn, wardrobeBtn.width / 2, wardrobeBtn.height / 2)
        compare(item.activeSubTab, "wardrobe")
        verify(findNamed(item, "wardrobePanel").visible)
        compare(findNamed(item, "privateCoupleSection").visible, false)

        var back = findNamed(item, "packTabBtn")
        mouseClick(back, back.width / 2, back.height / 2)
        compare(item.activeSubTab, "pack")
    }

    function test_entry_rows_render_chips_and_glyphs() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        item.activeSubTab = "readiness"
        var card = findNamed(item, "entryCard")
        verify(card)
        card.model = entryFixture
        compare(card.count, 3)
        // The empty plate yields to painted rows.
        var empty = findNamed(item, "readinessEmpty")
        verify(empty)
        compare(empty.visible, false)

        var row0 = findNamed(item, "reqRow0")
        verify(row0)
        var glyph = findNamed(row0, "reqGlyph")
        verify(glyph)
        compare(glyph.text, "✓")
        var chip = findNamed(row0, "reqChip")
        verify(chip)
        compare(chip.text, "6-month rule")

        var row1 = findNamed(item, "reqRow1")
        verify(row1)
        compare(findNamed(row1, "reqGlyph").text, "✓")
        compare(findNamed(row1, "reqChip").text, "eTA exempt")

        var row2 = findNamed(item, "reqRow2")
        verify(row2)
        compare(findNamed(row2, "reqGlyph").text, "⚠")
        compare(findNamed(row2, "reqChip").text, "90/180 rule")
    }

    function test_entry_question_mark_opens_details_popover() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        item.activeSubTab = "readiness"
        var card = findNamed(item, "entryCard")
        card.model = entryFixture
        var help = findNamed(item, "entryHelp")
        verify(help)
        verify(help.visible)
        var why = findNamed(item, "readinessWhy")
        verify(why)
        compare(why.visible, false)
        mouseClick(help, help.width / 2, help.height / 2)
        compare(why.visible, true)
        var body = findNamed(why, "whyBody")
        verify(body)
        compare(body.text, "Passport must be valid until 2027-04-12")
        mouseClick(why, why.width / 2, why.height / 2)
        compare(why.visible, false)
    }

    function test_luggage_rows_bind_luggage_calc() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        item.activeSubTab = "readiness"
        findNamed(item, "entryCard").model = entryFixture
        var weight = findNamed(item, "checkedWeight")
        verify(weight)
        compare(weight.text, LuggageCalc.checkedWeight.toFixed(1) + " kg")

        var fill = findNamed(item, "checkedBar")
        var track = findNamed(item, "checkedTrack")
        verify(fill)
        verify(track)
        var ratio = Math.min(1, LuggageCalc.checkedWeight / LuggageCalc.checkedLimit)
        // The fill sits 1 px inside the track on every edge.
        var inner = track.width - 2
        verify(Math.abs(fill.width - inner * ratio) < 0.6)

        var over = findNamed(item, "checkedOver")
        verify(over)
        // The singleton may already carry weight from another test in this
        // process, so the mark is pinned to the engine's own truth.
        compare(over.visible, LuggageCalc.isCheckedOver)
    }

    function test_luggage_unit_toggle_converts_to_lb() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        item.activeSubTab = "readiness"
        findNamed(item, "entryCard").model = entryFixture
        var lb = findNamed(item, "unitLb")
        verify(lb)
        mouseClick(lb, lb.width / 2, lb.height / 2)
        var weight = findNamed(item, "checkedWeight")
        compare(weight.text, LuggageCalc.kgToLbs(LuggageCalc.checkedWeight).toFixed(1) + " lb")
        var kg = findNamed(item, "unitKg")
        verify(kg)
        mouseClick(kg, kg.width / 2, kg.height / 2)
        compare(weight.text, LuggageCalc.checkedWeight.toFixed(1) + " kg")
    }

    function test_climate_cards_bind_climate_advisory() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        item.activeSubTab = "readiness"
        findNamed(item, "entryCard").model = entryFixture
        var rail = findNamed(item, "climateRail")
        verify(rail)
        rail.model = portFixture

        var card = findNamed(item, "climateCard0")
        verify(card)
        var temps = findNamed(card, "portTemps")
        verify(temps)
        var climate = ClimateAdvisory.climateForPort("Halifax")
        compare(temps.text, climate.tempMinC + "°–" + climate.tempMaxC + "°C")
        var badge = findNamed(card, "portBadge")
        verify(badge)
        compare(badge.text, "🌧 " + climate.rainProbabilityPct + "%")
        var chip0 = findNamed(item, "layerChip0")
        verify(chip0)
        var layers = ClimateAdvisory.recommendedLayers("Halifax")
        compare(findNamed(chip0, "chipLabel").text, layers[0])
        var chip1 = findNamed(item, "layerChip1")
        verify(chip1)
        compare(findNamed(chip1, "chipLabel").text, layers[1])
    }

    function test_climate_question_mark_opens_advisory_popover() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        item.activeSubTab = "readiness"
        findNamed(item, "entryCard").model = entryFixture
        var rail = findNamed(item, "climateRail")
        rail.model = portFixture
        var help = findNamed(item, "climateHelp")
        verify(help)
        mouseClick(help, help.width / 2, help.height / 2)
        var why = findNamed(item, "readinessWhy")
        compare(why.visible, true)
        var body = findNamed(why, "whyBody")
        compare(body.text, ClimateAdvisory.climateForPort("Halifax").advisoryText)
    }

    function test_carryon_near_limit_turns_warn() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        item.activeSubTab = "readiness"
        findNamed(item, "entryCard").model = entryFixture
        LuggageCalc.addItemWeight("carryon", 8, 1)
        var fill = findNamed(item, "carryOnBar")
        verify(fill)
        compare(fill.color.toString(), Skin.luggageNear.toString())
    }

    function test_row_tap_opens_specific_country_why_popover() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        item.activeSubTab = "readiness"
        var card = findNamed(item, "entryCard")
        card.model = entryFixture
        var row2 = findNamed(item, "reqRow2")
        verify(row2)
        // Tap the row where it is painted: the Column positions the new rows on
        // the next polish, and before that row2 still sits under the top switch.
        waitForRendering(w.contentItem)
        mouseClick(row2, row2.width / 2, row2.height / 2)
        var why = findNamed(item, "readinessWhy")
        compare(why.visible, true)
        compare(findNamed(why, "whyTitle").text, "Spain")
        compare(findNamed(why, "whyBody").text,
                "Schengen area. Check 90/180 rule and ETIAS (if applicable).")
    }

    function test_checked_overweight_turns_alert_and_marks() {
        var w = openHosted()
        var item = w.contentItem.children[0]
        verify(item)
        item.activeSubTab = "readiness"
        findNamed(item, "entryCard").model = entryFixture
        LuggageCalc.addItemWeight("checked", 30, 1)
        var fill = findNamed(item, "checkedBar")
        verify(fill)
        compare(fill.color.toString(), Skin.luggageOver.toString())
        var over = findNamed(item, "checkedOver")
        verify(over)
        compare(over.visible, true)
        compare(over.text, "!")
    }
}
