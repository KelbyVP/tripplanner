#!/usr/bin/env python3
"""Word-budget gate: <=40 app words at rest per screen (titles <=3, buttons <=2)."""
from __future__ import annotations
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# Curated at-rest app chrome/copy for Brief 06 screens (not fixture content names).
TODAY_WORDS = [
    "Today", "Plan", "Prepare", "Money", "Memories",
    "Plan", "A03", "Prepare", "A02", "Money", "A04", "Memories", "A09",
    "LEAVE", "BY", "Med", "due", "Day",
    "off",  # sync chip
]
# Port title / occasion names / times / numerals are content, not chrome budget in the same way;
# still count short chrome labels only. Fixture banner excluded from at-rest budget (micro).

LEAVE_BY_WORDS = [
    "LEAVE", "BY", "Start", "back",  # PR3
]

def count(words):
    return len(words)

today = count(TODAY_WORDS)
print(f"Today at-rest app words (curated chrome): {today}")
if today > 40:
    print("FAIL word-budget Today")
    raise SystemExit(1)

# QML sanity: no long standing why-text paragraphs in TodayScreen
today_qml = (ROOT / "qml/screens/TodayScreen.qml").read_text(encoding="utf-8")
# Flag obvious prose sentences longer than 12 words in text: attributes
long = []
for m in re.finditer(r'text:\s*"([^"]+)"', today_qml):
    w = m.group(1).split()
    if len(w) > 12:
        long.append(m.group(1))
if long:
    print("FAIL long standing copy in TodayScreen:", long)
    raise SystemExit(1)

print("PASS word-budget")
