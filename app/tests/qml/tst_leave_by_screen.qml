pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import TripPlanner.LeaveBy
import TripPlanner.LeaveByUi
import TripPlanner.Skin

// YOUR GROUP rows. C++ and look-lock pin the ViewModel; this is the QML seam.
// `model: 0` on the Repeater must fail this case, not only groupRowsExposeBehindAndDotColor.
TestCase {
    name: "LeaveByScreen"
    when: windowShown
    width: 400
    height: 700

    Component {
        id: screen
        LeaveByScreen {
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
        if (root.contentItem) {
            var viaContent = findNamed(root.contentItem, name)
            if (viaContent)
                return viaContent
        }
        return null
    }

    function test_group_repeater_binds_group_rows() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        verify(LeaveBy.hasGroup)
        var rows = findNamed(item, "groupRows")
        verify(rows)
        compare(rows.model, LeaveBy.groupRows)
    }

    function test_subtraction_repeater_binds_subtraction_rows() {
        var item = createTemporaryObject(screen, this)
        verify(item)
        var rows = findNamed(item, "subtractionRows")
        verify(rows)
        compare(rows.model, LeaveBy.subtractionRows)
    }
}
