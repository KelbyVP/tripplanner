import QtQuick
import QtTest
import TripPlanner.Skin
import TripPlanner.Ports

// Brief 23 PR 2. The port emergency drawer's QML contract: a modal bottom
// sheet over a scrim, the 56 dp penRed call button, the category pills,
// the phrase cards, and the copy toast. Every word the sheet paints is a
// bind to the EmergencyPort view model. Entry points are TP-3 and live
// elsewhere: nothing here opens the sheet from a screen.

TestCase {
    id: root
    name: "PortEmergencySheet"
    when: windowShown
    width: 400
    height: 700

    property bool numberCopiedSpy: false
    property bool addressCopiedSpy: false

    Connections {
        target: EmergencyPort
        function onNumberCopied() { root.numberCopiedSpy = true }
        function onAddressCopied() { root.addressCopiedSpy = true }
    }

    Component {
        id: sheet
        PortEmergencySheet { }
    }

    // The EmergencyPort singleton is process-wide and shares state across
    // tests; the category filter is the one a pill tap leaves behind.
    function cleanup() {
        EmergencyPort.selectCategory("All")
    }

    function findNamed(item, name) {
        if (!item)
            return null
        if (item.objectName === name)
            return item
        var kids = item.children
        for (var i = 0; kids && i < kids.length; ++i) {
            var hit = findNamed(kids[i], name)
            if (hit)
                return hit
        }
        return null
    }

    function findInSheet(sheetObj, name) {
        return findNamed(sheetObj.contentItem, name)
    }

    function openSheet() {
        var item = createTemporaryObject(sheet, this)
        verify(item)
        item.open()
        wait(500)
        verify(item.opened)
        return item
    }

    function test_sheet_is_a_modal_bottom_drawer() {
        var item = createTemporaryObject(sheet, this)
        verify(item)
        compare(item.objectName, "portEmergencySheet")
        compare(item.edge, Qt.BottomEdge)
        compare(item.modal, true)
        // 85% of the 700 dp harness window, per app-spec 2.5.
        verify(item.height > 594 && item.height < 596)
    }

    function test_selectPort_sets_title_and_agent() {
        EmergencyPort.selectPort("Barcelona")
        var item = openSheet()
        compare(EmergencyPort.agencyName, "BCN Port Agency")
        compare(EmergencyPort.localEmergencyNumber, "112")
        var title = findInSheet(item, "emergencyTitle")
        verify(title)
        compare(title.text, "Barcelona")
        var country = findInSheet(item, "emergencyCountry")
        verify(country)
        compare(country.text, "Spain")
    }

    function test_call_button_is_56dp_pen_red() {
        EmergencyPort.selectPort("Ponta Delgada")
        var item = openSheet()
        var button = findInSheet(item, "emergencyCallButton")
        verify(button)
        verify(button.visible)
        compare(button.height, 56)
        verify(button.width >= 48)
        compare(button.color, Skin.penRed)
        compare(EmergencyPort.callLabel, "Call 112")
    }

    function test_call_button_reaches_the_vm_dial_fallback() {
        EmergencyPort.selectPort("Ponta Delgada")
        var item = openSheet()
        numberCopiedSpy = false
        var button = findInSheet(item, "emergencyCallButton")
        verify(button)
        mouseClick(button, button.width / 2, button.height / 2)
        // The desktop harness has no telephony handler, so K6's clipboard
        // fallback fires and numberCopied() crosses the bind.
        verify(numberCopiedSpy)
    }

    function test_category_pills_filter_phrases() {
        EmergencyPort.selectPort("Ponta Delgada")
        var item = openSheet()
        var pills = findInSheet(item, "emergencyPills")
        verify(pills)
        var dining = findInSheet(item, "emergencyPillDining")
        verify(dining)
        var diningLabel = findNamed(dining, "emergencyPillLabel")
        verify(diningLabel)
        compare(diningLabel.text, "Dining")
        mouseClick(dining, dining.width / 2, dining.height / 2)
        compare(EmergencyPort.selectedCategory, "Dining")
        compare(EmergencyPort.selectedCategoryLabel, "Dining")
        var phrases = EmergencyPort.phrases
        verify(phrases.length > 0)
        for (var i = 0; i < phrases.length; ++i)
            compare(phrases[i].category, "Dining")
        var sawPortugueseCheck = false
        for (var j = 0; j < phrases.length; ++j)
            if (phrases[j].translated === "A conta, por favor")
                sawPortugueseCheck = true
        verify(sawPortugueseCheck)
        var firstCard = findInSheet(item, "phraseCard")
        verify(firstCard)
        var firstTranslated = findNamed(firstCard, "phraseTranslated")
        verify(firstTranslated)
        compare(firstTranslated.text, EmergencyPort.phrases[0].translated)
        var all = findInSheet(item, "emergencyPillAll")
        verify(all)
        mouseClick(all, all.width / 2, all.height / 2)
        compare(EmergencyPort.selectedCategory, "")
        compare(EmergencyPort.selectedCategoryLabel, "All")
        compare(EmergencyPort.phrases.length, 5)
    }

    function test_copy_rows_show_the_copied_toast() {
        numberCopiedSpy = false
        addressCopiedSpy = false
        EmergencyPort.selectPort("Barcelona")
        var item = openSheet()
        var phone = findInSheet(item, "emergencyPhoneCopy")
        var address = findInSheet(item, "emergencyAddressCopy")
        var toast = findInSheet(item, "emergencyCopyToast")
        verify(phone)
        verify(address)
        verify(toast)
        verify(!toast.visible)
        mouseClick(phone, phone.width / 2, phone.height / 2)
        verify(numberCopiedSpy)
        compare(toast.text, EmergencyPort.copyToast)
        compare(toast.text, "Copied")
        verify(toast.visible)
        mouseClick(address, address.width / 2, address.height / 2)
        verify(addressCopiedSpy)
        verify(toast.visible)
        wait(1000)
        verify(!toast.visible)
    }

    function test_scrim_tap_dismisses() {
        var item = openSheet()
        // The drawer fills the bottom 85%; a press above it lands on the
        // modal scrim and dismisses the sheet.
        mouseClick(root, 10, 10)
        wait(500)
        verify(!item.opened)
    }
}
