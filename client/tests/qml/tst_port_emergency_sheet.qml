import QtQuick
import QtTest
import TripPlanner.Skin
import TripPlanner.Ports

// Brief 23 PR 2. The sheet is registered under TripPlanner.Ports with the
// ViewModel exposed as the EmergencyPort singleton. These tests drive the
// ViewModel through the sheet (self-hosting smoke test, no diary entry point -
// that wiring is TP-3).
TestCase {
    id: suite
    name: "PortEmergencySheet"
    when: windowShown
    width: 400
    height: 700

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
        if (root.contentItem) {
            var viaContent = findNamed(root.contentItem, name)
            if (viaContent)
                return viaContent
        }
        return null
    }

    Component {
        id: sheetType
        PortEmergencySheet {
        }
    }

    function test_selectPort_setsTitle() {
        EmergencyPort.selectPort("Barcelona")
        compare(EmergencyPort.portName, "Barcelona")
        compare(EmergencyPort.agencyName, "BCN Port Agency")
        compare(EmergencyPort.localEmergencyNumber, "112")
    }

    function test_callButton_visibleAndSized() {
        var sheet = createTemporaryObject(sheetType, suite)
        verify(sheet)
        EmergencyPort.selectPort("Motril")
        var btn = findNamed(sheet, "emergencyCallButton")
        verify(btn)
        compare(btn.visible, true)
        verify(btn.width >= 48)
        compare(btn.height, 56)
    }

    function test_categoryPills_filterPhrases() {
        var sheet = createTemporaryObject(sheetType, suite)
        verify(sheet)
        EmergencyPort.selectPort("Barcelona")
        var dining = findNamed(sheet, "categoryPillDining")
        verify(dining)
        dining.clicked()
        compare(EmergencyPort.selectedCategory, "Dining")
        compare(EmergencyPort.phrases.length, 1)
        compare(EmergencyPort.phrases[0].category, "Dining")
        compare(EmergencyPort.phrases[0].english, "Check, please")
    }

    function test_phrases_include_all_categories_for_port() {
        EmergencyPort.selectPort("Madeira")
        compare(EmergencyPort.portName, "Madeira")
        verify(EmergencyPort.phrases.length >= 4)
    }
}
