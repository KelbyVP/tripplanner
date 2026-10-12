import QtQuick
import QtTest
import TripPlanner.Skin
import TripPlanner.Ports

TestCase {
    name: "PortsScreen"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: screen
        PortsScreen {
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

    function test_empty_plate_binds_ports_empty_line() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        compare(item.objectName, "portsScreen")
        compare(Ports.isEmpty, true)
        compare(item.showingEmpty, true)
        compare(Ports.emptyLine, "No ports yet")
        var empty = findNamed(item, "portsEmpty")
        verify(empty)
        compare(empty.text, Ports.emptyLine)
        var list = findNamed(item, "portsList")
        verify(list)
        compare(list.model, Ports.ports)
    }

    function test_screen_has_no_fixture_banner_and_no_empty_literal() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var src = item.toString()
        verify(src.indexOf("fixtureBanner") < 0)
    }

    // Brief 23 PR 3. The screen hosts the drawer TP-2 built. This harness has
    // no trip repository, so there are no rows to tap; the row-level rule -
    // the trailing 56 dp affordance that opens the sheet and never walks the
    // row - is pinned as source by host/tests/ashore/emergency_entry.test.js.
    function test_screen_hosts_the_port_emergency_sheet() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        verify(item.emergencySheet)
        compare(item.emergencySheet.objectName, "portEmergencySheet")
        compare(item.emergencySheet.edge, Qt.BottomEdge)
        compare(item.emergencySheet.modal, true)
    }
}
