#!/usr/bin/env python3
"""Word-budget gate for the client chrome.

This gate counts QML text literals and the nav labels of the C++ destination
table. Bound chrome (the Today.* and LeaveBy.* strings the
ViewModels compose) is counted in tst_hero_chrome.cpp from the
allow-list getters, per screen, at rest. A renamed bind that is not
in CHROME or CONTENT fails the gate, so a screen cannot paint an
unknown name.

Content is not chrome. Occasion-sheet detail binds stay out of the count.
CaptureBar is icon-only at rest. Toast strings live on Capture; they are
not at-rest chrome. BIND_RE is `Today|LeaveBy|Ports|Pack|Memories|Screening|Chrome`. Bound chrome is a C++ pin.

SCREEN_WORD_BUDGET enforces the docs/app-spec.md section 2.8 per-screen
40-word at-rest ceiling so static QML labels do not need to be laundered
through C++ getters to stay under a single whole-app sum.
"""
from __future__ import annotations
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# Per-screen at-rest word budget (docs/app-spec.md section 2.8).
SCREEN_WORD_BUDGET = 40
LITERAL_WORD_CAP = 12

_qml_dirs = [
    ROOT / "app" / "qml",
    ROOT / "features" / "today" / "qml",
    ROOT / "features" / "leave-by" / "qml",
]
SCAN = sorted(
    p.relative_to(ROOT).as_posix()
    for d in _qml_dirs if d.is_dir()
    for p in d.rglob("*.qml")
)
# Every screen under client/qml, read off the directory rather than named one
# file at a time. It WAS four hand-typed filenames - PortsScreen, PackScreen,
# MemoriesScreen, ScreeningScreen - each appended as its brief landed, and
# CaptureScreen.qml was never appended: its `text: "Import"` sat outside the
# word count and its `Capture.backLabel` outside the bind check, on a shipped
# overlay. A list of screens beside a growing set of screens drifts; the
# directory does not.
#
# client/qml/capture/ is the one exclusion and it is a rule, not an omission:
# CameraView and ImportSheet exist only while the camera or the picker is open,
# so their words are not at-rest chrome, exactly as the toast strings are not.
# Non-screen files in the directory (Theme.qml, JournalGrain.qml) carry no text
# and cost nothing to scan.
_client_qml = ROOT / "client" / "qml"
if _client_qml.is_dir():
    SCAN.extend(p.relative_to(ROOT).as_posix() for p in _client_qml.glob("*.qml"))
SCAN.extend([
    "features/travel/qml/TravelItemSection.qml",
    "features/travel/qml/TravelItemCard.qml",
])
SCAN = sorted(set(SCAN))

# Names a screen may bind. Unknown bind name fails the gate.
# Today at rest: journalLine, dateLabel, ashoreRange, postcardCaption,
# stampPlace, stampRegion, stampDate, plus LeaveBy.leaveByLabel / leaveBy.
# Leave-by at rest: the LeaveBy names below. closeLabel is not at rest.
CHROME = {
    "Today.journalLine",
    "Today.dateLabel",
    "Today.ashoreRange",
    "Today.postcardCaption",
    "Today.stampPlace",
    "Today.stampRegion",
    "Today.stampDate",
    "Today.fixtureBanner",
    # app-spec 5.2 sync strip. Absent at rest, so it adds no at-rest word; it is
    # listed here so a rename fails this gate instead of painting an unknown bind.
    "Today.syncChip",
    "Today.clockChangeAdvisory",
    # Diary filter chips. Binds, so they spend no chrome budget. The row is
    # hidden under look-lock and when the day has one category.
    "Today.activeCategory",
    "Today.categoryChoices",
    # The tooltip chooses a sentence from the fault enum. The bind is the
    # comparison, not a painted word, so it adds nothing to the chrome count.
    "Today.syncFault",
    "Today.closeLabel",
    "Today.addEventLabel",
    "Today.saveEventLabel",
    "Today.eventTimePlaceholder",
    "Today.eventTitlePlaceholder",
    "Today.eventNotePlaceholder",
    "LeaveBy.clockLine",
    "LeaveBy.clockChangeAdvisory",
    "LeaveBy.positionLabel",
    "LeaveBy.leaveBy",
    "LeaveBy.leaveByMeta",
    "LeaveBy.locationTitle",
    "LeaveBy.locationMeta",
    "LeaveBy.slackLine",
    "LeaveBy.groupTitle",
    "LeaveBy.fixtureBanner",
    "LeaveBy.liveLine",
    "LeaveBy.pageTitle",
    "LeaveBy.leaveByLabel",
    "LeaveBy.standbyTitle",
    "LeaveBy.standbyMeta",
    "LeaveBy.backLabel",
    # Brief 13 PR 6. The working behind the numeral, why there is none, what to
    # do about it, the agent to call, the phone clock at the foot, and the same
    # sync strip Today paints. subtractionLabel is the disclosure affordance:
    # it is a bind rather than a literal because this gate measures exactly
    # CHROME_BUDGET today, so one `text: "..."` would fail it.
    "LeaveBy.primaryAction",
    "LeaveBy.deviceClockLine",
    "LeaveBy.portAgent",
    "LeaveBy.unavailableReason",
    "LeaveBy.syncChip",
    "LeaveBy.subtractionLabel",
    # Brief 13 PR 7a, K18. Whether a local alarm is standing. Silent whenever
    # one is, and on a build that raises none, so it adds no at-rest literal.
    "LeaveBy.alarmState",
    # Brief 14 K17, K22. The four share slots, bound through the one ShareSlot
    # component rather than repeated four times, and the line a refused tap
    # paints. The refusal is absent at rest, so like Today.syncChip it adds no
    # at-rest word and is listed so a rename fails this gate first.
    "LeaveBy.shareHeadingBackLabel",
    "LeaveBy.shareAtPierLabel",
    "LeaveBy.shareStillOutLabel",
    "LeaveBy.shareStopLabel",
    "LeaveBy.shareRefusalLine",
    # Brief 16 K14 / K24. Honest empty plate. Three words on the ViewModel, not
    # a QML literal, and they do not consume the 23-word chrome budget.
    "Ports.emptyLine",
    # Brief 23. Trailing action on a port row. A bind, so it spends no chrome
    # words. The sheet it opens lives under client/qml/ports, outside this scan.
    "Ports.emergencyLabel",
    # Brief 20 K25, K26. In Town empty plate copy ("No plan for this place yet.").
    "InTown.emptyLine",
    # Brief 20 PR 2 / PR 5, K25 / K26. The one at-rest line a window paints
    # (Tell us about you. / Your picks. / Waiting on ... / Offline.), the fixed
    # control labels, and the number stepper. Binds, not literals, so a rename
    # fails here first and none of them spends the chrome budget.
    "InTown.statusLine",
    "InTown.beginLabel",
    "InTown.retakeLabel",
    "InTown.cantLabel",
    "InTown.skipLabel",
    "InTown.interviewNextLabel",
    "InTown.interviewBackLabel",
    "InTown.interviewDoneLabel",
    "InTown.interviewMinusLabel",
    "InTown.interviewPlusLabel",
    "Pack.emptyLine",
    "Pack.takeLabel",
    "Pack.leaveLabel",
    "Pack.gapBanner",
    "Pack.travelerLabel",
    "Pack.fixtureBanner",
    "Pack.writeMessage",
    "Memories.emptyLine",
    "Memories.filterEmptyLine",
    "Memories.dayHeading",
    "Memories.trashLabel",
    "Memories.keepLabel",
    "Memories.trashAction",
    "Memories.confirmLabel",
    "Memories.restoreLabel",
    "Memories.captionLabel",
    "Memories.scopeLabel",
    "Memories.enrollLabel",
    "Memories.enrollPromptLine",
    "Memories.confirmMatchLabel",
    "Memories.bannerLine",

    "Memories.approveDayLabel",
    "Memories.shareDayLabel",
    "Memories.chooseDayLabel",
    "Memories.needsDayLabel",
    "Memories.useForNextLabel",
    "Memories.pendingBadge",
    "Memories.photoLabel",
    "Memories.videoLabel",
    "Memories.voiceLabel",
    "Memories.takePhotoLabel",
    "Memories.takeVideoLabel",
    "Memories.takeVoiceLabel",
    "Memories.stopLabel",
    "Memories.localOnlyLine",
    "Memories.libraryLabel",
    "Memories.backLabel",
    "Memories.resetLabel",
    "Memories.noteLabel",
    # Step 5: the open picture's next/previous and Done. Binds, so they spend no
    # chrome budget, and a rename fails this gate instead of painting an unknown
    # string.
    "Memories.nextLabel",
    "Memories.previousLabel",
    "Memories.doneLabel",
    "Memories.allLabel",
    "Memories.shareDayBlockedLine",
    # Product-spec 14.6. The Drive backup offer on the Memories screen: the two
    # controls and the two lines under them. All binds, so none spends the
    # chrome budget, and a rename fails this gate instead of painting an
    # unknown string. Google Photos is not a choice and names no bind here.
    "Memories.connectDriveLabel",
    "Memories.notNowLabel",
    "Memories.noOffPhoneCopyLine",
    "Memories.driveSpaceLine",
    # Brief 19 PR 5, the proposed-share gallery. The page title, the two group
    # titles from product-spec 10.7, both empty plates, the override control and
    # its undo, and the one line that says the app has no model yet. All binds,
    # so none of them spends the 23-word chrome budget, and a rename fails here.
    "Screening.pageTitle",
    "Screening.proposedTitle",
    "Screening.heldBackTitle",
    "Screening.proposedEmptyLine",
    "Screening.heldBackEmptyLine",
    "Screening.overrideLabel",
    "Screening.undoLabel",
    "Screening.overriddenLabel",
    "Screening.notReadyLine",
    "Screening.backLabel",
    # Brief 15. The capture overlay's list of local takes. Both binds were
    # invisible to this gate until 2026-09-06: the file was not scanned and
    # `Capture` was not a name BIND_RE knew, so a rename here failed nothing.
    "Capture.backLabel",
    "Capture.emptyLine",
    # AWT add-photos / capture toast. Toast empty at rest (transient).
    # addPhotosLabel is day-header chrome; listed so a rename fails here.
    "Capture.toast",
    "Memories.addPhotosLabel",
    # Brief 21 K8. Cash envelope empty copy.
    "Money.emptyLine",
    # Brief 22 K9. Prepare readiness empty copy.
    "Prepare.emptyLine",
    # The §2.7 skin-category map settings screen. The title, the two buttons,
    # the None a row shows while it proposes nothing, and the eight category
    # labels — all binds, so a rename fails this gate instead of painting an
    # unknown name. Skin choice chips are catalogue display names, not chrome.
    "Settings.mapTitle",
    "Settings.backLabel",
    "Settings.resetLabel",
    "Settings.noneLabel",
    "Settings.sunDayAtplaceLabel",
    "Settings.sunDayIntransitLabel",
    "Settings.brightDayIntransitLabel",
    "Settings.indoorDayDuskLabel",
    "Settings.indoorNightIntransitLabel",
    "Settings.darkNightAtplaceLabel",
    "Settings.darkNightIntransitLabel",
    "Settings.leavebySunLabel",
    # TDD 01 6.4.13 / step 3.10. app-spec 4.2's persistent frame. Four binds,
    # every one of them silent when the client has nothing to say: no trip, no
    # scope row, no inbox, a synced day. They are binds rather than literals so
    # a rename fails this gate, and because none of them is a fixed word.
    "Chrome.tripLine",
    "Chrome.scopeLabel",
    "Chrome.badgeText",
    "Chrome.statusLine",
    "Chrome.syncFault",
    # TP-13 trip gate. Empty plate and sheets bind these; no at-rest literals.
    "TripGate.brandLine",
    "TripGate.emptyLine",
    "TripGate.createLabel",
    "TripGate.selectTitle",
    "TripGate.newTripTitle",
    "TripGate.namePlaceholder",
    "TripGate.saveLabel",
    "TripGate.cancelLabel",
    "TripGate.settingsLabel",
    "TripGate.aboutTitle",
    "TripGate.versionLine",
    # TP-14 Plan home tiles and section head.
    "Plan.tripName",
    "Plan.tripKindLabel",
    "Plan.tripDateSpan",
    "Plan.cruiseTileLabel",
    "Plan.flightTileLabel",
    "Plan.hotelTileLabel",
    "Plan.otherTileLabel",
    "Plan.portsSectionLabel",
}

# Occasion / group body copy. The screen binds these, but they are content.
CONTENT = {
    "Today.detailTime",
    "Today.detailName",
    "Today.detailBody",
    "Pack.whyLead",
    "Pack.whyRest",
    "Memories.selectedCaption",
    "Memories.selectedTranscript",
    "Memories.selectedWhen",
    "Memories.selectedWhere",
    "Memories.placeUnknownLine",
    "Memories.selectedKind",
    "Memories.durationLine",
    "Memories.trashLeaveLine",
    "Memories.noMatchLine",
    "Memories.pickerFallbackLine",
    "Memories.confidenceWord",
    "Memories.reasonLine",
    # Brief 20 PR 2 / PR 5. The interview prompt and progress line come from
    # the pack, and the hero and place heading come from the pack and the
    # look-locked window. Content, not chrome: the words change per place and
    # per question, so they are pinned by data tests, not by this count.
    "InTown.interviewPrompt",
    "InTown.progressLine",
    "InTown.placeHeading",
    "InTown.heroLine",
    "InTown.interviewNumberValue",
}

ALLOWED = CHROME | CONTENT

# `label:` is here as well as `text:` because a bind routed through a reusable
# component's property is still a bind the screen paints. The destination
# table's own labels are C++ literals now, so they never reach this pattern - it
# requires a Today. or LeaveBy. prefix - and they stay counted by NAV_RE below.
# Any capitalised singleton, not a hand-typed alternation of the ones that
# existed when this line was last edited. It WAS
# `Today|LeaveBy|Ports|Pack|Memories|Screening|Chrome`, so a screen bound to a
# singleton missing from that list had every one of its binds vanish from this
# gate rather than fail it - which is what happened to `Capture.backLabel`. An
# unknown name is now a failure, and the failure names it.
# A bind may be Singleton.prop or Singleton.part.prop. The old pattern
# stopped at the first dot, so a nested property was invisible to the gate.
BIND_RE = re.compile(
    r"(?:text|label):\s*([A-Z][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)+)"
)
LITERAL_RE = re.compile(r'text:\s*"([^"]+)"')
# TDD 01 step 3.8. The destination table moved from app/qml/Destinations.qml to
# kit/DestinationCatalogue.cpp, so the nav words are read there. NAV_RE is the
# pattern that reads the nav labels. The C++ test tst_destination_catalogue
# holds the table itself.
NAV_RE = re.compile(r'\.label = QStringLiteral\("([^"]+)"\)')


def words(text: str) -> int:
    return len(text.split())


def literals(qml_text: str) -> list[str]:
    """Every string a screen paints from a literal, not from a ViewModel."""
    return LITERAL_RE.findall(qml_text)


def bound_names(qml_text: str) -> list[str]:
    """Every Today.X / LeaveBy.X name a screen paints."""
    return BIND_RE.findall(qml_text)


DESTINATION_TABLE = ROOT / "kit" / "DestinationCatalogue.cpp"
destinations = DESTINATION_TABLE.read_text(encoding="utf-8")
# Only the TabRow block carries nav labels a person reads on the bar. The five
# app-spec DestinationRow labels are the shortcut vocabulary, not painted
# chrome, so counting them would charge the budget for words nobody sees.
tab_block = destinations.split("DestinationCatalogue::tabs()", 1)
if len(tab_block) != 2:
    print("FAIL word-budget: DestinationCatalogue.cpp has no tabs() table")
    raise SystemExit(1)
nav_labels = NAV_RE.findall(tab_block[1])
if not nav_labels:
    print("FAIL word-budget: the destination table named no nav label")
    raise SystemExit(1)
nav_words = sum(words(label) for label in nav_labels)

found: list[str] = []
names: list[str] = []
per_screen_words: dict[str, int] = {}
for rel in SCAN:
    qml = (ROOT / rel).read_text(encoding="utf-8")
    screen_literals = literals(qml)
    found.extend(screen_literals)
    names.extend(bound_names(qml))
    per_screen_words[rel] = sum(words(s) for s in screen_literals)

unknown = sorted({name for name in names if name not in ALLOWED})
failed = False
if unknown:
    print(f"FAIL word-budget: unknown bind names {unknown}")
    failed = True

if nav_words > SCREEN_WORD_BUDGET:
    print(f"FAIL word-budget: nav labels {nav_words} over {SCREEN_WORD_BUDGET}")
    failed = True

over_budget = {rel: c for rel, c in per_screen_words.items() if c > SCREEN_WORD_BUDGET}
max_screen = max(per_screen_words, key=per_screen_words.get) if per_screen_words else "none"
max_words = per_screen_words.get(max_screen, 0)
print(f"per-screen word budget: max {max_words}/{SCREEN_WORD_BUDGET} ({max_screen}), nav {nav_words}/{SCREEN_WORD_BUDGET}")
if over_budget:
    for rel, count in sorted(over_budget.items()):
        print(f"FAIL word-budget: {rel} has {count} words (over {SCREEN_WORD_BUDGET})")
    failed = True

long_copy = [s for s in found if words(s) > LITERAL_WORD_CAP]
if long_copy:
    print("FAIL long standing copy:", long_copy)
    failed = True

nested = bound_names('text: Memories.detail.title\nlabel: Today.journalLine\n')
if nested != ["Memories.detail.title", "Today.journalLine"]:
    print(f"FAIL word-budget: nested binds parsed as {nested}")
    failed = True

if failed:
    raise SystemExit(1)
print("PASS word-budget")
