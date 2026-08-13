import QtQuick
import QtTest
import TripPlanner

// Bindings, not tautologies: assert the resolved path string, never
// source === Today.heroSource, and never stamp.color === Skin.stampFill.
TestCase {
    id: suite
    name: "JournalPhoto"
    when: windowShown
    width: 400
    height: 360

    Component {
        id: photoComponent
        JournalPhoto {
            width: 360
        }
    }

    function findNamed(root, name) {
        if (!root)
            return null
        if (root.objectName === name)
            return root
        var kids = root.children
        for (var i = 0; i < kids.length; ++i) {
            var hit = findNamed(kids[i], name)
            if (hit)
                return hit
        }
        return null
    }

    function test_halifax_source_is_the_resolved_postcard() {
        var photo = createTemporaryObject(photoComponent, suite)
        verify(photo)
        var img = findNamed(photo, "heroImage")
        verify(img)
        compare(img.source.toString(),
                "qrc:/qt/qml/TripPlanner/assets/artwork/day4-halifax.830fb332.webp")
        tryCompare(img, "status", Image.Ready, 3000)
    }

    function test_plate_when_source_is_the_port_plate() {
        var photo = createTemporaryObject(photoComponent, suite, {
            heroUrl: "qrc:/qt/qml/TripPlanner/assets/placeholders/plate_port.webp"
        })
        verify(photo)
        var img = findNamed(photo, "heroImage")
        verify(img)
        compare(img.source.toString(),
                "qrc:/qt/qml/TripPlanner/assets/placeholders/plate_port.webp")
        tryCompare(img, "status", Image.Ready, 3000)
    }

    function test_plate_sits_behind_the_image_and_fills_it() {
        var photo = createTemporaryObject(photoComponent, suite)
        verify(photo)
        var plate = findNamed(photo, "heroPlate")
        var img = findNamed(photo, "heroImage")
        verify(plate)
        verify(img)
        compare(plate.width, img.width)
        compare(plate.height, img.height)
        compare(plate.x, img.x)
        compare(plate.y, img.y)
        verify(plate.z <= img.z)
    }

    function test_scrim_fills_the_stamp_and_is_opaque() {
        var photo = createTemporaryObject(photoComponent, suite)
        verify(photo)
        var stamp = findNamed(photo, "stamp")
        var scrim = findNamed(photo, "stampScrim")
        verify(stamp)
        verify(scrim)
        compare(scrim.width, stamp.width)
        compare(scrim.height, stamp.height)
        compare(scrim.opacity, 1.0)
    }
}
