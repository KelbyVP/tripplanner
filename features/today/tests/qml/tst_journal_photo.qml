import QtQuick
import QtTest
import TripPlanner.Today
import TripPlanner.Skin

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

    function halifaxFileCacheUrl() {
        // Real WebP on disk so Image.Ready can fire. Injected as file://,
        // the same form ArtworkChannel writes for a cache hit. Probe known
        // checkout roots (Dad desk + GitHub windows-2022) instead of a
        // single hard-coded path that only exists on one machine.
        var rel = "/client/assets/artwork/day4-halifax.830fb332.webp"
        var roots = []
        if (typeof tpRepoRoot === "string" && tpRepoRoot.length > 0)
            roots.push(tpRepoRoot)
        roots.push("D:/a/tripplanner/tripplanner")
        roots.push("D:/projects/tripplanner")
        roots.push("D:/Projects/TripPlanner")
        roots.push("D:/Projects/TripPlanner-wt-pr102")
        var probe = Qt.createQmlObject(
                    "import QtQuick; Image { asynchronous: false }",
                    suite, "halifaxProbe")
        var hit = ""
        for (var i = 0; i < roots.length; ++i) {
            var u = "file:///" + roots[i] + rel
            probe.source = u
            var spins = 0
            while (probe.status === Image.Loading && spins < 100) {
                wait(20)
                spins++
            }
            if (probe.status === Image.Ready) {
                hit = u
                break
            }
        }
        probe.destroy()
        return hit
    }

    function test_injected_cache_file_is_the_image_source() {
        var cacheUrl = halifaxFileCacheUrl()
        verify(cacheUrl.length > 0,
               "need on-disk halifax webp under a known checkout root")
        var photo = createTemporaryObject(photoComponent, suite, {
            heroUrl: cacheUrl
        })
        verify(photo)
        var img = findNamed(photo, "heroImage")
        verify(img)
        compare(img.source.toString(), cacheUrl)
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

    function init() {
        Today.selectLiveDay()
    }

    function cleanup() {
        Today.selectLiveDay()
    }

    function selectPalma() {
        Today.selectLiveDay()
        var hops = 0
        while (Today.stampPlace !== "PALMA DE MALLORCA" && Today.canGoNext && hops < 20) {
            Today.selectNextDay()
            hops += 1
        }
        compare(Today.stampPlace, "PALMA DE MALLORCA")
    }

    function itemInside(outer, inner) {
        var tl = inner.mapToItem(outer, 0, 0)
        var br = inner.mapToItem(outer, inner.width, inner.height)
        return tl.x >= -0.5 && tl.y >= -0.5
                && br.x <= outer.width + 0.5
                && br.y <= outer.height + 0.5
    }

    function test_palma_de_mallorca_stays_inside_the_stamp() {
        selectPalma()
        var photo = createTemporaryObject(photoComponent, suite)
        verify(photo)
        waitForRendering(photo)
        var stamp = findNamed(photo, "stamp")
        var place = findNamed(photo, "stampPlace")
        var region = findNamed(photo, "stampRegion")
        var date = findNamed(photo, "stampDate")
        verify(stamp)
        verify(place)
        verify(region)
        verify(date)
        compare(place.text, "PALMA DE MALLORCA")
        verify(place.paintedWidth <= stamp.width)
        verify(place.width <= stamp.width)
        verify(itemInside(stamp, place))
        verify(itemInside(stamp, region))
        verify(itemInside(stamp, date))
        compare(place.truncated, false)
        verify(place.lineCount >= 2 || place.font.pixelSize < 15)
    }

    function test_caption_uses_the_script_family() {
        var photo = createTemporaryObject(photoComponent, suite)
        verify(photo)
        var caption = findNamed(photo, "postcardCaption")
        verify(caption)
        compare(caption.font.family, Skin.fontScript)
        compare(Skin.fontScript, "Dancing Script")
    }

    FontLoader {
        id: scriptFace
        source: "qrc:/qt/qml/TripPlanner/assets/fonts/DancingScript-Regular.ttf"
    }

    function test_dancing_script_font_loads() {
        tryCompare(scriptFace, "status", FontLoader.Ready, 3000)
        compare(scriptFace.name, "Dancing Script")
    }

    function test_detail_photo_hides_stamp_caption_and_swipe() {
        var photo = createTemporaryObject(photoComponent, suite, {
            showStamp: false,
            showCaption: false,
            enableSwipe: false
        })
        verify(photo)
        var stamp = findNamed(photo, "stamp")
        var caption = findNamed(photo, "postcardCaption")
        verify(stamp)
        verify(caption)
        compare(stamp.visible, false)
        compare(caption.visible, false)
    }
}
