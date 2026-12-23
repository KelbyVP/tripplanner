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
_client_qml = ROOT / "client" / "qml"
if _client_qml.is_dir():
    SCAN.extend(p.relative_to(ROOT).as_posix() for p in _client_qml.glob("*.qml"))
SCAN.extend([
    "features/travel/qml/TravelItemSection.qml",
    "features/travel/qml/TravelItemCard.qml",
])
SCAN = sorted(set(SCAN))

CHROME = {
    "Today.journalLine",
    "Today.dateLabel",
    "Today.ashoreRange",
    "Today.postcardCaption",
    "Today.stampPlace",
    "Today.stampRegion",
    "Today.stampDate",
    "Today.fixtureBanner",
    "Today.syncChip",
    "Today.clockChangeAdvisory",
    "Today.activeCategory",
    "Today.categoryChoices",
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
    "LeaveBy.primaryAction",
    "LeaveBy.deviceClockLine",
    "LeaveBy.portAgent",
    "LeaveBy.unavailableReason",
    "LeaveBy.syncChip",
    "LeaveBy.subtractionLabel",
    "LeaveBy.alarmState",
    "LeaveBy.shareHeadingBackLabel",
    "LeaveBy.shareAtPierLabel",
    "LeaveBy.shareStillOutLabel",
    "LeaveBy.shareStopLabel",
    "LeaveBy.shareRefusalLine",
    "Ports.emptyLine",
    "Ports.emergencyLabel",
    "Ports.inTownLabel",
    "InTown.emptyLine",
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
    "Memories.nextLabel",
    "Memories.previousLabel",
    "Memories.doneLabel",
    "Memories.allLabel",
    "Memories.shareDayBlockedLine",
    "Memories.connectDriveLabel",
    "Memories.notNowLabel",
    "Memories.noOffPhoneCopyLine",
    "Memories.driveSpaceLine",
    "Memories.voyageHeaderTitle",
    "Memories.metricSailedLabel",
    "Memories.metricCountriesLabel",
    "Memories.metricDaysLabel",
    "Memories.metricPortsLabel",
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
    "Capture.backLabel",
    "Capture.emptyLine",
    "Capture.toast",
    "Memories.addPhotosLabel",
    "Money.emptyLine",
    "Prepare.emptyLine",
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
    "Chrome.tripLine",
    "Chrome.scopeLabel",
    "Chrome.badgeText",
    "Chrome.statusLine",
    "Chrome.syncFault",
    "TripGate.brandLine",
    "TripGate.emptyLine",
    "TripGate.createLabel",
    "TripGate.selectTitle",
    "TripGate.newTripTitle",
    "TripGate.namePlaceholder",
    "TripGate.saveLabel",
    "TripGate.cancelLabel",
    "TripGate.settingsLabel",
    "TripGate.themeSettingsLabel",
    "TripGate.aboutTitle",
    "TripGate.versionLine",
    "Plan.tripName",
    "Plan.tripKindLabel",
    "Plan.tripDateSpan",
    "Plan.cruiseTileLabel",
    "Plan.flightTileLabel",
    "Plan.hotelTileLabel",
    "Plan.otherTileLabel",
    "Plan.portsSectionLabel",
    "Today.skinChipLabel",
    "Today.emergencyLabel",
    "Today.editEventLabel",
    "Today.deleteEventLabel",
    "Today.saveEditLabel",
    "Today.cashRequiredLabel",
    "LeaveBy.walkModeLabel",
    "LeaveBy.taxiModeLabel",
    "LeaveBy.bufferMinusLabel",
    "LeaveBy.bufferPlusLabel",
    "LeaveBy.bufferValueLine",
    "InTown.breakdownButtonLabel",
    "Screening.proposedTabLabel",
    "Screening.heldBackTabLabel",
    "Screening.audienceLine",
    "Screening.firstNoticeLine",
    "Screening.dismissNoticeLabel",
    "Screening.approveLabel",
    "Screening.revokeLabel",
    "Screening.previewTimeLine",
    "Settings.autoSkinProposals",
    "Settings.autoProposalTitle",
    "Settings.autoProposalOnLabel",
    "Settings.autoProposalOffLabel",
    "Settings.devicesTitle",
    "Settings.storageSummaryLine",
    "Settings.currentDeviceBadge",
    "Settings.revokeDeviceLabel",
    "Settings.revokedDeviceBadge",
    "Settings.inviteTitle",
    "Settings.mintInviteLabel",
    "Chrome.scopeConfirmationLine",
    "TripGate.editTripTitle",
    "TripGate.startPlaceholder",
    "TripGate.endPlaceholder",
    "TripGate.saveChangesLabel",
    "TripGate.editLabel",
    "TripGate.deleteLabel",
    "Plan.segmentsSectionLabel",
    "Plan.addSegmentLabel",
    "Plan.newSegmentTitle",
    "Plan.editSegmentTitle",
    "Plan.clockOffsetTitle",
    "Plan.minusOffsetLabel",
    "Plan.plusOffsetLabel",
    "Plan.editActionLabel",
    "Plan.deleteActionLabel",
    "Plan.saveActionLabel",
    "Plan.cancelActionLabel",
    "Plan.formatClockOffset",
}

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
    "Memories.voyageDistanceLine",
    "Memories.voyageCountriesLine",
    "Memories.voyageDurationLine",
    "Memories.voyagePortSeaLine",
    "Memories.voyageSpanLine",
    "InTown.interviewPrompt",
    "InTown.progressLine",
    "InTown.placeHeading",
    "InTown.heroLine",
    "InTown.interviewNumberValue",
    "Today.detailMetaLine",
    "Today.detailBookingLine",
    "InTown.effectiveAshoreLine",
    "InTown.ashoreBreakdownLine",
    "InTown.partySplitLine",
    "Settings.mintedInviteCode",
    "Settings.mintedInviteMeta",
}

ALLOWED = CHROME | CONTENT

BIND_RE = re.compile(
    r"(?:text|label):\s*([A-Z][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)+)"
)
LITERAL_RE = re.compile(r'text:\s*"([^"]+)"')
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
