import QtQuick
import QtTest
import TripPlanner.Skin

TestCase {
    id: suite
    name: "Theme"
    when: windowShown
    width: 400
    height: 700

    function test_skin_exposes_its_tokens() {
        verify(Skin.skinId.length > 0)
        verify(Skin.skinName.length > 0)
        verify(Skin.ok !== undefined)
        verify(Skin.stampFill !== undefined)
    }

    function test_ladder_fills_are_distinct() {
        var ids = ["programme", "port", "deck", "night", "plain"]
        for (var i = 0; i < ids.length; ++i) {
            Skin.setSkin(ids[i])
            verify(Skin.ok.toString() !== Skin.warn.toString())
            verify(Skin.warn.toString() !== Skin.alert.toString())
            verify(Skin.ok.toString() !== Skin.alert.toString())
        }
        Skin.setSkin("programme")
    }

    function test_skin_change_reaches_qml() {
        var before = Skin.skinId
        Skin.setSkin("night")
        compare(Skin.skinId, "night")
        verify(Skin.kraft !== undefined)

        Skin.setSkin(before)
        compare(Skin.skinId, before)
    }

    function test_unknown_skin_falls_back() {
        Skin.setSkin("no-such-skin")
        compare(Skin.skinId, "programme")
    }

    function test_theme_owns_page_insets() {
        compare(Theme.pageMargin, 14)
        compare(Theme.pageInset, 20)
        compare(Theme.cueInset, 20)
        compare(Theme.polaroidWidthRatio, 0.835)
        compare(Theme.stampWidth, 132)
        compare(Theme.stampHeight, 80)
        compare(Theme.stampInnerInset, 10)
        compare(Theme.diaryRowHeight, 72)
        compare(Theme.diaryCriticalRowHeight, 98)
        compare(Theme.diaryHeadDateOnly, 34)
        compare(Theme.diaryHeadWithAshore, 52)
        compare(typeof Theme.phoneChrome, "boolean")
    }

    function test_programme_tokens_are_fixed() {
        Skin.setSkin("programme")
        compare(Skin.kraft.toString(), "#e8dcc6")
        compare(Skin.card.toString(), "#f2e9d6")
        compare(Skin.ink.toString(), "#2b2a26")
        compare(Skin.penRed.toString(), "#a3301e")
        compare(Skin.navy.toString(), "#1f3a5f")
    }

    function test_sheet_motion_tokens_are_tunable() {
        verify(Theme.sheetOpenDuration >= 220 && Theme.sheetOpenDuration <= 320)
        verify(Theme.sheetCloseDuration >= 220 && Theme.sheetCloseDuration <= 320)
        compare(Theme.sheetOpenEasing, Easing.OutCubic)
        compare(Theme.sheetCloseEasing, Easing.InCubic)
        verify(Theme.sheetFadeStart > 0 && Theme.sheetFadeStart < 1)
        compare(Theme.sheetScrimDuration, Theme.sheetOpenDuration)
        verify(Theme.scrim.a > 0 && Theme.scrim.a < 1)
    }
}
