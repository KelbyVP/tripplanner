import QtQuick
import QtQuick.Controls
import QtTest
import TripPlanner
import TripPlanner.Today
import TripPlanner.Skin

// The sheet must grow from the tapped row even when the page is not at
// the window origin. Look-lock uses the desktop preview: AppFrame centres
// a phone column, so Overlay origin and page origin are not the same.
TestCase {
    id: suite
    name: "OccasionSheet"
    when: windowShown
    width: 400
    height: 700

    Item {
        id: page
        x: 80
        y: 40
        width: 280
        height: 620

        Item {
            id: row
            x: 16
            y: 120
            width: 248
            height: 72
        }
    }

    OccasionSheet {
        id: sheet
        page: page
    }

    Item {
        id: tinyPage
        width: 280
        height: 80
        Item {
            id: tinyRow
            width: 248
            height: 72
        }
    }

    OccasionSheet {
        id: tinySheet
        page: tinyPage
    }

    function findCard() {
        var kids = sheet.contentItem.children
        for (var i = 0; i < kids.length; ++i) {
            if (kids[i].clip === true && kids[i].radius !== undefined)
                return kids[i]
        }
        return null
    }

    function test_card_overlay_origin_matches_row_when_page_is_offset() {
        compare(page.x, 80)
        compare(page.y, 40)

        // Geometry only: freeze at the start pose so motion is not under test.
        sheet.enter = null
        sheet.openFrom(row)

        var overlay = Overlay.overlay
        verify(overlay)

        var card = findCard()
        verify(card)

        var cardAt = card.mapToItem(overlay, 0, 0)
        var rowAt = row.mapToItem(overlay, 0, 0)
        fuzzyCompare(cardAt.x, rowAt.x, 1)
        fuzzyCompare(cardAt.y, rowAt.y, 1)

        sheet.close()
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

    function test_long_body_caps_height_and_scrolls() {
        verify(tinySheet.openHeight <= tinyPage.height)
        verify(tinySheet.openHeight <= tinyPage.height - 48)
        tinySheet.enter = null
        tinySheet.openFrom(tinyRow)
        var flick = findNamed(tinySheet, "sheetFlick")
        verify(flick)
        tinySheet.close()
    }

    function test_sheet_shows_occasion_photo() {
        Today.selectedOccasion = 0
        sheet.enter = null
        sheet.openFrom(row)
        var photo = findNamed(sheet, "occasionPhoto")
        verify(photo)
        var img = findNamed(photo, "heroImage")
        verify(img)
        verify(img.source.toString().indexOf("http://") < 0)
        compare(photo.showStamp, false)
        compare(photo.showCaption, false)
        compare(photo.enableSwipe, false)
        var stamp = findNamed(photo, "stamp")
        verify(stamp)
        compare(stamp.visible, false)
        sheet.close()
    }
}
