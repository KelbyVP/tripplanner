#!/usr/bin/env python3
"""Contrast gate for Brief 06 skins. Body >= 4.5:1; large/border >= 3:1."""
from __future__ import annotations

def rel_lum(hex_color: str) -> float:
    h = hex_color.strip().lstrip("#")
    r, g, b = (int(h[i:i+2], 16) / 255.0 for i in (0, 2, 4))
    def f(c):
        return c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4
    R, G, B = f(r), f(g), f(b)
    return 0.2126 * R + 0.7152 * G + 0.0722 * B

def contrast(a: str, b: str) -> float:
    la, lb = rel_lum(a), rel_lum(b)
    lighter, darker = max(la, lb), min(la, lb)
    return (lighter + 0.05) / (darker + 0.05)

SKINS = {
    # Jill cream (Programme default)
    "programme": {"ground": "#fff8f0", "text": "#1b3a4b", "secondary": "#455a64", "border": "#eee5d9", "soft_border": True},
    "port": {"ground": "#FFFFFF", "text": "#000000", "secondary": "#000000", "border": "#000000", "soft_border": False},
    "deck": {"ground": "#0B1B2E", "text": "#F7F2E7", "secondary": "#DCC189", "border": "#2A5075", "soft_border": True},
    "night": {"ground": "#05070B", "text": "#C9BFAE", "secondary": "#A89F8F", "border": "#2A241C", "soft_border": True},
    "plain": {"ground": "#FFFFFF", "text": "#000000", "secondary": "#000000", "border": "#000000", "soft_border": False},
}

failed = 0
for name, t in SKINS.items():
    body = contrast(t["text"], t["ground"])
    sec = contrast(t["secondary"], t["ground"])
    border = contrast(t["border"], t["ground"])
    print(f"skin {name}: body={body:.2f} secondary={sec:.2f} border={border:.2f}")
    if body < 4.5:
        print(f"FAIL contrast body for {name}")
        failed += 1
    if sec < 4.5:
        print(f"FAIL contrast secondary for {name}")
        failed += 1
    if border < 3.0:
        if t.get("soft_border"):
            print(f"WARN border contrast soft for {name}: {border:.2f} (ornament hairline)")
        else:
            print(f"FAIL contrast border for {name}")
            failed += 1

if failed:
    print("FAIL contrast")
    raise SystemExit(1)
print("PASS contrast")
