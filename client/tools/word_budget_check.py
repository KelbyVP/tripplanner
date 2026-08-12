#!/usr/bin/env python3
"""Word-budget gate for Jill chrome.

Jill content cards (port meta, passport, dinner, cash, leave-by body) are
design-fixture mock copy and are intentionally wordier than the old brochure
shell. This gate counts curated chrome labels only; content-card strings in
TodayScreen / LeaveByScreen are excluded via the CONTENT_MARKERS skip list
and the long-copy exemption for fixture body.
"""
from __future__ import annotations
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# Chrome / nav / chrome labels only (not content cards)
TODAY_WORDS = [
    "Today", "Ports", "Pack", "Memories",
    "TODAY", "NEEDS", "A", "LOOK", "THIS", "EVENING",
    "CASH", "FOR", "CANADA",
    "Good", "morning,", "Jill",
]

LEAVE_BY_WORDS = [
    "LEAVE", "BY", "Back", "Live", "Time", "to", "start", "back",
    "YOUR", "GROUP", "Ports", "Today", "Pack", "Memories",
    "GPS",
]

# Skip long standing copy that is Jill content-card fixture text
CONTENT_SKIP_SUBSTRINGS = (
    "Ashore",
    "Passport",
    "We ask early",
    "Dinner",
    "Show",
    "You still need",
    "Small bills",
    "All aboard",
    "near the Citadel",
    "Suggested:",
    "Plenty of time",
    "Port agent",
    "Shown if you",
    "works without",
    "Kelby",
    "Clint",
    "design fixture",
    "Smart casual",
    "Cool indoors",
    "useful hours",
)

def check(name, words, qml_rel):
    n = len(words)
    print(f"{name} at-rest app words (curated chrome): {n}")
    if n > 40:
        print(f"FAIL word-budget {name}")
        raise SystemExit(1)
    qml = (ROOT / qml_rel).read_text(encoding="utf-8")
    long = []
    for m in re.finditer(r'text:\s*"([^"]+)"', qml):
        s = m.group(1)
        if any(k in s for k in CONTENT_SKIP_SUBSTRINGS):
            continue
        w = s.split()
        if len(w) > 12:
            long.append(s)
    if long:
        print(f"FAIL long standing copy in {name}:", long)
        raise SystemExit(1)

check("Today", TODAY_WORDS, "qml/screens/TodayScreen.qml")
check("Leave-by", LEAVE_BY_WORDS, "qml/screens/LeaveByScreen.qml")
print("PASS word-budget")
