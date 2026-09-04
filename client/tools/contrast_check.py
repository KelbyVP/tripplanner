#!/usr/bin/env python3
"""Contrast gate for the Brief 06 client.

The gate reads the colours the app really ships. Skin tokens come out of
`src/theme/SkinCatalogue.cpp`. Theme.qml holds geometry and derived
alphas only. Nothing is copied into this file, so a palette edit cannot
leave the gate measuring a colour that no screen uses any more.

Floor: 4.5:1 for body text, 3:1 for text at 24 px and above in bold.
"""
from __future__ import annotations
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

BODY_FLOOR = 4.5


def rel_lum(hex_color: str) -> float:
    h = hex_color.strip().lstrip("#")
    r, g, b = (int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))

    def f(c):
        return c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4

    R, G, B = f(r), f(g), f(b)
    return 0.2126 * R + 0.7152 * G + 0.0722 * B


def contrast(a: str, b: str) -> float:
    la, lb = rel_lum(a), rel_lum(b)
    lighter, darker = max(la, lb), min(la, lb)
    return (lighter + 0.05) / (darker + 0.05)


def read_skins() -> dict[str, dict[str, str]]:
    """Every skin in the normative table, with the hex values it ships."""
    src = (ROOT / "kit" / "SkinCatalogue.cpp").read_text(encoding="utf-8")
    ids = dict(re.findall(r'(\w+)\.id = QStringLiteral\("([^"]+)"\);', src))
    skins: dict[str, dict[str, str]] = {}
    for var, field, value in re.findall(
            r'(\w+)\.(\w+) = QColor::fromString\("(#[0-9a-fA-F]{6})"\);', src):
        if var not in ids:
            continue
        skins.setdefault(ids[var], {})[field] = value.lower()
    if not skins:
        raise SystemExit("FAIL contrast: SkinCatalogue.cpp named no skin")
    return skins


# Every text-on-ground pair the shipped screens really paint. Token names,
# not hex: the value always comes from SkinCatalogue.cpp.
SKIN_PAIRS = [
    ("ink on kraft", "ink", "kraft", BODY_FLOOR),
    ("navy on kraft", "navy", "kraft", BODY_FLOOR),
    ("muted on kraft", "muted", "kraft", BODY_FLOOR),
    ("penRed on kraft", "penRed", "kraft", BODY_FLOOR),
    ("ink on card", "ink", "card", BODY_FLOOR),
    ("navy on card", "navy", "card", BODY_FLOOR),
    ("muted on card", "muted", "card", BODY_FLOOR),
    ("penRed on card", "penRed", "card", BODY_FLOOR),
    ("frame on penRed", "frame", "penRed", BODY_FLOOR),
    ("frame on navy", "frame", "navy", BODY_FLOOR),
    ("frame on ink", "frame", "ink", BODY_FLOOR),
    ("kraft on ink", "kraft", "ink", BODY_FLOOR),
    ("frame on ok", "frame", "ok", BODY_FLOOR),
    ("frame on warn", "frame", "warn", BODY_FLOOR),
    ("frame on alert", "frame", "alert", BODY_FLOOR),
    ("penRed on stampFill", "penRed", "stampFill", BODY_FLOOR),
    # app-spec 4.2's persistent frame on the dark leave-by ground. Its ink and
    # its status line are both `card` there; `penRed on navy` was the pair the
    # frame shipped with and no skin clears 2.4:1 on it.
    ("card on navy", "card", "navy", BODY_FLOOR),
]


failed = 0

for name, tokens in sorted(read_skins().items()):
    missing = [role for _, fg, bg, _ in SKIN_PAIRS for role in (fg, bg)
               if role not in tokens]
    if missing:
        print(f"FAIL contrast: skin {name} is missing", sorted(set(missing)))
        failed += 1
        continue
    for label, fg, bg, floor in SKIN_PAIRS:
        ratio = contrast(tokens[fg], tokens[bg])
        print(f"skin {name}: {label}: {tokens[fg]} on {tokens[bg]} = "
              f"{ratio:.2f} (floor {floor})")
        if ratio < floor:
            print(f"FAIL contrast {label} for {name}: {ratio:.2f}")
            failed += 1

if failed:
    print("FAIL contrast")
    raise SystemExit(1)
print("PASS contrast")
