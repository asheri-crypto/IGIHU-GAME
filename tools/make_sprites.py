#!/usr/bin/env python3
"""IGIHU asset pipeline: cuts every full-body character out of the roster poster
("The Shattered Crown"), removes the background, repairs the legs hidden by the
name plates and writes transparent PNG sprites the game animates.

Usage:  python3 tools/make_sprites.py art/roster_shattered_crown.webp assets/sprites

Algorithms (pure NumPy + Python, no extra libraries):
  * background mask  = flood fill (BFS) from the crop border through smooth, dark, grey pixels
  * name plate repair = per-column linear interpolation between the rows above and below the plate
  * neighbour removal = connected-component labelling (BFS), keep the component under the centre
  * soft edges        = 3x3 box blur of the alpha channel
"""
import sys
from collections import deque
from pathlib import Path

import numpy as np
from PIL import Image

# id, centre-x, top, plate-top, plate-bottom, feet-y, half-width
ROW1 = ["fallen_count", "black_sorceress", "shadow_assassin", "warlord", "crimson_lady",
        "arcane_seer", "dread_queen", "void_prince", "iron_inquisitor", "frost_enchantress"]
ROW1_X = [92, 249, 405, 551, 702, 858, 1011, 1165, 1320, 1461]
ROW2 = ["brigand_lord", "plague_master", "cult_leader", "ruin_knight", "poison_priestess",
        "ogre_chieftain", "dancer_of_death", "shadow_general", "dark_alchemist", "masked_herald"]
ROW2_X = [92, 251, 409, 554, 699, 846, 1004, 1163, 1320, 1457]

CHARS = []
for cid, x in zip(ROW1, ROW1_X):
    CHARS.append((cid, x, 74 if cid == "arcane_seer" else 58, 316, 360, 362, 86))
for cid, x in zip(ROW2, ROW2_X):
    CHARS.append((cid, x, 360, 604, 652, 735, 70 if cid == "masked_herald" else 86))
CHARS.append(("lysandros", 668, 646, 932, 988, 1022, 165))
CHARS.append(("keza", 925, 646, 932, 988, 1022, 150))


def background_mask(rgb):
    """Flood fill from the border through background-like pixels (BFS)."""
    h, w, _ = rgb.shape
    f = rgb.astype(np.int32)
    lum = f.mean(axis=2)
    sat = f.max(axis=2) - f.min(axis=2)
    pad = np.pad(lum, 1, mode="edge")
    local = sum(pad[1 + dy:h + 1 + dy, 1 + dx:w + 1 + dx] for dy in (-1, 0, 1) for dx in (-1, 0, 1)) / 9.0
    smooth = np.abs(lum - local) < 9
    bg_like = (lum > 8) & (lum < 78) & (sat < 26) & smooth
    seen = np.zeros((h, w), bool)
    q = deque()
    for x in range(w):
        for y in (0, h - 1):
            if bg_like[y, x] and not seen[y, x]:
                seen[y, x] = True; q.append((y, x))
    for y in range(h):
        for x in (0, w - 1):
            if bg_like[y, x] and not seen[y, x]:
                seen[y, x] = True; q.append((y, x))
    while q:
        y, x = q.popleft()
        for ny, nx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
            if 0 <= ny < h and 0 <= nx < w and not seen[ny, nx] and bg_like[ny, nx]:
                seen[ny, nx] = True; q.append((ny, nx))
    return seen


def keep_main_component(fg, cx):
    """Connected-component labelling; keeps the biggest blob touching the centre column."""
    h, w = fg.shape
    label = np.zeros((h, w), np.int32)
    sizes = {}
    cur = 0
    for sy in range(h):
        for sx in range(w):
            if fg[sy, sx] and not label[sy, sx]:
                cur += 1; label[sy, sx] = cur; n = 0
                q = deque([(sy, sx)])
                while q:
                    y, x = q.popleft(); n += 1
                    for ny, nx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
                        if 0 <= ny < h and 0 <= nx < w and fg[ny, nx] and not label[ny, nx]:
                            label[ny, nx] = cur; q.append((ny, nx))
                sizes[cur] = n
    centre = [l for l in np.unique(label[:, max(0, cx - 12):cx + 12]) if l]
    if not centre:
        return fg
    main = max(centre, key=lambda l: sizes[l])
    keep = label == main
    # also keep large blobs (weapons, capes) that are not touching the crop's side edges
    for l, n in sizes.items():
        if l != main and n > 400:
            ys, xs = np.nonzero(label == l)
            if xs.min() > 2 and xs.max() < w - 3 and ys.max() > h * .35:   # ignore fragments of the row above
                keep |= label == l
    return keep


def repair_plate(rgb, y0, y1, x0, x1, below_ok):
    """Paint over the name plate by blending the rows just above and below it."""
    out = rgb.copy().astype(np.float32)
    top = out[y0 - 2].copy()
    bot = out[min(y1 + 2, out.shape[0] - 1)].copy() if below_ok else np.full_like(top, out[0, 0])
    for y in range(y0, y1 + 1):
        t = (y - y0) / max(1, y1 - y0)
        out[y, x0:x1] = top[x0:x1] * (1 - t) + bot[x0:x1] * t
    return out.astype(np.uint8)


def main():
    src = Path(sys.argv[1] if len(sys.argv) > 1 else "art/roster_shattered_crown.webp")
    dst = Path(sys.argv[2] if len(sys.argv) > 2 else "assets/sprites")
    dst.mkdir(parents=True, exist_ok=True)
    img = np.array(Image.open(src).convert("RGB").resize((1536, 1024), Image.LANCZOS))
    meta = []
    for cid, cx, top, p0, p1, feet, hw in CHARS:
        x0, x1 = max(0, cx - hw), min(img.shape[1], cx + hw)
        if cid == "lysandros": x1 = cx + 128     # Keza's cape starts here
        if cid == "keza": x0 = cx - 100          # Lysandros' cape ends here
        row1 = feet - p1 < 10                  # top row: nothing visible below the plate
        bottom = p1 + 2 if row1 else feet
        crop = img[top:bottom, x0:x1].copy()
        # repair the plate area (plate is ~150 px wide, centred)
        px0, px1 = max(0, (cx - 78) - x0), min(crop.shape[1], (cx + 78) - x0)
        crop = repair_plate(crop, p0 - top, min(p1 - top, crop.shape[0] - 3), px0, px1, not row1)
        bgm = background_mask(crop)
        fg = keep_main_component(~bgm, cx - x0)
        if cid in ("lysandros", "keza"):          # the row above reaches down to the heroes' heads
            head = cx - x0
            fg[:70, :max(0, head - 48)] = False
            fg[:70, head + 48:] = False
            fg[:10, :] = False
        alpha = fg.astype(np.float32)
        pad = np.pad(alpha, 1, mode="edge")
        alpha = sum(pad[1 + dy:alpha.shape[0] + 1 + dy, 1 + dx:alpha.shape[1] + 1 + dx] for dy in (-1, 0, 1) for dx in (-1, 0, 1)) / 9.0
        h = alpha.shape[0]
        if row1:   # legs fade into the fog where the plate hid them
            fade0 = p0 - top - 25
            for y in range(max(0, fade0), h):
                alpha[y] *= max(0.0, 1.0 - (y - fade0) / (h - fade0))
        rgba = np.dstack([crop, (alpha * 255).astype(np.uint8)])
        ys, xs = np.nonzero(alpha > .05)
        rgba = rgba[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
        foot_x = cx - x0 - xs.min()
        Image.fromarray(rgba, "RGBA").save(dst / f"{cid}.png")
        meta.append(f'  "{cid}": {{"w": {rgba.shape[1]}, "h": {rgba.shape[0]}, "footX": {foot_x}, "fadedFeet": {"true" if row1 else "false"}}}')
        print(f"{cid:18s} {rgba.shape[1]}x{rgba.shape[0]}")
    (dst / "sprites.json").write_text("{\n" + ",\n".join(meta) + "\n}\n")


if __name__ == "__main__":
    main()
