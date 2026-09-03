#!/usr/bin/env python3
"""Word-budget gate for the client chrome.

This gate counts QML text literals, Destinations.qml nav labels, and
stubLine copy. Bound chrome (the Today.* and LeaveBy.* strings the
ViewModels compose) is counted in tst_hero_chrome.cpp from the
allow-list getters, per screen, at rest. A renamed bind that is not
in CHROME or CONTENT fails the gate, so a screen cannot paint an
unknown name.

Content is not chrome. Occasion-sheet detail binds stay out of the count.
CaptureBar is icon-only at rest. Toast strings live on Capture; they are
not at-rest chrome. BIND_RE is `Today|LeaveBy|Ports|Pack|Memories|Screening`. Bound chrome is a C++ pin.

CHROME_BUDGET is the measured literal + nav + stub total. Do not cut
shipping copy to fit a number.
"""
from __future__ import annotations
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# Measured after stubLine joined the count.
CHROME_BUDGET = 23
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
# PortsScreen lives under client/qml with Capture, but Capture literals are not
# at-rest chrome. Scan this one file so Ports.emptyLine is gated.
_ports = ROOT / "client" / "qml" / "PortsScreen.qml"
if _ports.is_file():
    SCAN.append(_ports.relative_to(ROOT).as_posix())
_pack = ROOT / "client" / "qml" / "PackScreen.qml"
if _pack.is_file():
    SCAN.append(_pack.relative_to(ROOT).as_posix())
_memories = ROOT / "client" / "qml" / "MemoriesScreen.qml"
if _memories.is_file():
    SCAN.append(_memories.relative_to(ROOT).as_posix())
# Brief 19 PR 5. The proposed-share gallery is the highest-consequence copy in
# the product, so every string on it is a bind and this gate names them.
_screening = ROOT / "client" / "qml" / "ScreeningScreen.qml"
if _screening.is_file():
    SCAN.append(_screening.relative_to(ROOT).as_posix())
SCAN.sort()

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
    "Today.closeLabel",
    "LeaveBy.clockLine",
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
    "Pack.emptyLine",
    "Pack.takeLabel",
    "Pack.leaveLabel",
    "Pack.gapBanner",
    "Pack.travelerLabel",
    "Pack.fixtureBanner",
    "Pack.writeMessage",
    "Memories.emptyLine",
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
    "Memories.needsDayLabel",
    "Memories.useForNextLabel",
    "Memories.pendingBadge",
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
}

# Occasion / group body copy. The screen binds these, but they are content.
CONTENT = {
    "Today.detailTime",
    "Today.detailName",
    "Today.detailBody",
    "Pack.whyLead",
    "Pack.whyRest",
    "Memories.selectedCaption",
    "Memories.selectedKind",
    "Memories.durationLine",
    "Memories.trashLeaveLine",
    "Memories.noMatchLine",
    "Memories.pickerFallbackLine",
    "Memories.shareDayBlockedLine",
    "Memories.confidenceWord",
    "Memories.reasonLine",
}

ALLOWED = CHROME | CONTENT

# `label:` is here as well as `text:` because a bind routed through a reusable
# component's property is still a bind the screen paints. Destinations.qml's own
# `label:` entries are literals, so they never reach this pattern - it requires a
# Today. or LeaveBy. prefix - and they stay counted by NAV_RE below.
BIND_RE = re.compile(r"(?:text|label):\s*(Today|LeaveBy|Ports|Pack|Memories|Screening)\.([A-Za-z_][A-Za-z0-9_]*)")
LITERAL_RE = re.compile(r'text:\s*"([^"]+)"')
NAV_RE = re.compile(r'label:\s*"([^"]+)"')
STUB_RE = re.compile(r'stubLine:\s*"([^"]*)"')


def words(text: str) -> int:
    return len(text.split())


def literals(qml_text: str) -> list[str]:
    """Every string a screen paints from a literal, not from a ViewModel."""
    return LITERAL_RE.findall(qml_text)


def bound_names(qml_text: str) -> list[str]:
    """Every Today.X / LeaveBy.X name a screen paints."""
    return [f"{singleton}.{prop}" for singleton, prop in BIND_RE.findall(qml_text)]


destinations = (ROOT / "app" / "qml" / "Destinations.qml").read_text(encoding="utf-8")
nav_labels = NAV_RE.findall(destinations)
if not nav_labels:
    print("FAIL word-budget: Destinations.qml named no nav label")
    raise SystemExit(1)
nav_words = sum(words(label) for label in nav_labels)
stub_words = sum(words(line) for line in STUB_RE.findall(destinations) if line)

found: list[str] = []
names: list[str] = []
for rel in SCAN:
    qml = (ROOT / rel).read_text(encoding="utf-8")
    found.extend(literals(qml))
    names.extend(bound_names(qml))

unknown = sorted({name for name in names if name not in ALLOWED})
failed = False
if unknown:
    print(f"FAIL word-budget: unknown bind names {unknown}")
    failed = True

literal_words = sum(words(s) for s in found)
total = literal_words + nav_words + stub_words
print(f"at-rest chrome words: {total} (qml {literal_words} + nav {nav_words} + stub {stub_words})")
if total > CHROME_BUDGET:
    print(f"FAIL word-budget: {total} over {CHROME_BUDGET}")
    failed = True

long_copy = [s for s in found if words(s) > LITERAL_WORD_CAP]
if long_copy:
    print("FAIL long standing copy:", long_copy)
    failed = True

if failed:
    raise SystemExit(1)
print("PASS word-budget")
