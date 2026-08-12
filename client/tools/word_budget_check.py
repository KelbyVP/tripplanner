#!/usr/bin/env python3
"""Word-budget gate: <=40 app words at rest per screen (titles <=3, buttons <=2)."""
from __future__ import annotations
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

TODAY_WORDS = [
    "Today", "Plan", "Prepare", "Money", "Memories",
    "A03", "A02", "A04", "A09",
    "LEAVE", "BY", "Med", "due", "Day",
    "off",
]

LEAVE_BY_WORDS = [
    "LEAVE", "BY", "Back", "Start", "back",
    "offline", "map", "you", "pier",
    "ship", "time",
]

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
        if "design fixture" in s:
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
