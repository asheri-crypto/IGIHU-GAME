#!/usr/bin/env python3
"""IGIHU asset pipeline: cuts the 22 character portraits out of the character poster.

Usage:  python3 tools/make_portraits.py art/characters_poster.webp assets/portraits
Produces <id>.png (portrait, 340x440) for every character plus poster.png (full art).
"""
import sys
from pathlib import Path
from PIL import Image, ImageFilter, ImageEnhance

# id, centre-x, top-y, bottom-y   (coordinates in the 1671x940 poster)
ROW1 = [("fallen_count", 113), ("black_sorceress", 281), ("shadow_assassin", 419), ("warlord", 563),
        ("crimson_lady", 727), ("arcane_seer", 884), ("dread_queen", 1060), ("void_prince", 1230),
        ("iron_inquisitor", 1382), ("frost_enchantress", 1556)]
ROW2 = [("brigand_lord", 113), ("plague_master", 280), ("cult_leader", 437), ("ruin_knight", 596),
        ("poison_priestess", 756), ("ogre_chieftain", 913), ("dancer_of_death", 1078),
        ("shadow_general", 1237), ("dark_alchemist", 1406), ("masked_herald", 1558)]
HEROES = [("lysandros", 700, 630, 860), ("keza", 1000, 630, 860)]


def crop(img, cx, top, bottom, out):
    h = bottom - top
    w = int(h * 340 / 440)
    box = (max(0, cx - w // 2), top, min(img.width, cx + w // 2), bottom)
    p = img.crop(box).resize((340, 440), Image.LANCZOS)
    p = p.filter(ImageFilter.UnsharpMask(radius=1.2, percent=60, threshold=2))
    p = ImageEnhance.Contrast(p).enhance(1.06)
    p.save(out)


def main():
    src = Path(sys.argv[1] if len(sys.argv) > 1 else "art/characters_poster.webp")
    dst = Path(sys.argv[2] if len(sys.argv) > 2 else "assets/portraits")
    dst.mkdir(parents=True, exist_ok=True)
    img = Image.open(src).convert("RGB")
    sx, sy = img.width / 1671, img.height / 940
    img = img.resize((1671, 940), Image.LANCZOS) if (sx, sy) != (1, 1) else img
    for cid, cx in ROW1:
        crop(img, cx, 62, 282, dst / f"{cid}.png")
    for cid, cx in ROW2:
        crop(img, cx, 330, 550, dst / f"{cid}.png")
    for cid, cx, t, b in HEROES:
        crop(img, cx, t, b, dst / f"{cid}.png")
    img.save(dst / "poster.png")
    print(f"wrote {len(ROW1) + len(ROW2) + len(HEROES)} portraits to {dst}")


if __name__ == "__main__":
    main()
