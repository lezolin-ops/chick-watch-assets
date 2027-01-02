#!/usr/bin/env python3
"""Deterministic cleanup for chick wardrobe worn sprites ("先画后抠" cutouts).

Usage:
  python3 clean_wardrobe_sprites.py --src <wardrobe_dir> --dst <out_dir>
      [--only wear_side/plaid_scarf.png ...] [--no-repair]

--src must contain wear/, wear_side/, sprites/ (same layout as
docs/design/wardrobe). Output keeps the same subfolders, file names and exact
pixel dimensions, so it is a drop-in replacement for pack_wardrobe.py.

Pipeline per sprite:
  0) Known-defect repairs (only when the defect is detected):
       - sprites/sunglasses.png : rebuild the missing right lens by mirroring the
         intact left lens across the 98px canvas centre and add a short bridge.
       - wear_side/plaid_scarf.png : erase the stray red nubbin at the top-left.
  1) Kill faint veil (alpha <= 20) and tiny detached specks (safe area threshold,
     keeps legit multi-part items).
  2) 4x supersampled alpha contour smoothing + ~0.6px inward trim -> smooth AA.
  3) Edge colour decontamination: semi-transparent / outer-ring pixels get their
     RGB from the nearest clean interior pixels (premultiplied, alpha-weighted),
     removing chick-yellow spill and grey/white matte remnants. Item-aware:
     yellow straw keeps its own yellow; white/cream items (pink collar, bows,
     beanie pom-pom) are never treated as "white halo".
  4) RGB of fully transparent pixels is zeroed.
"""
import argparse
import os
from collections import deque

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

WORN_16 = [
    "wear/straw.png", "sprites/bow_clip.png", "sprites/sunglasses.png", "wear/beanie.png",
    "sprites/mint_bow.png", "wear/pink_collar.png", "wear/red_bandana.png", "wear/plaid_scarf.png",
    "wear_side/straw.png", "wear_side/bow_clip.png", "wear_side/sunglasses.png", "wear_side/beanie.png",
    "wear_side/mint_bow.png", "wear_side/pink_collar.png", "wear_side/red_bandana.png", "wear_side/plaid_scarf.png",
]
# Items whose own colour is yellow/straw -> yellow edge pixels are legitimate.
YELLOW_ITEMS = {"wear/straw.png", "wear_side/straw.png", "sprites/straw.png"}
# Items that are (partly) white/cream -> never classify light edge pixels as halo.
WHITE_ITEMS = {"wear/pink_collar.png", "wear_side/pink_collar.png", "sprites/pink_collar.png",
               "sprites/bow_clip.png", "wear_side/bow_clip.png",
               "sprites/mint_bow.png", "wear_side/mint_bow.png"}
# Beanie: red body + cream pom-pom. Light pixels are only protected in the pom-pom
# zone (detected per image), handled inside clean_rgba via light_protect mask.


def remove_tiny_islands(alpha, min_px=40, min_ratio=0.015):
    fg = alpha > 0
    h, w = fg.shape
    vis = np.zeros((h, w), dtype=bool)
    comps = []
    for y in range(h):
        for x in range(w):
            if fg[y, x] and not vis[y, x]:
                q = deque([(y, x)])
                vis[y, x] = True
                pts = []
                while q:
                    cy, cx = q.popleft()
                    pts.append((cy, cx))
                    for ny in range(max(0, cy - 1), min(h, cy + 2)):
                        for nx in range(max(0, cx - 1), min(w, cx + 2)):
                            if fg[ny, nx] and not vis[ny, nx]:
                                vis[ny, nx] = True
                                q.append((ny, nx))
                comps.append(pts)
    if not comps:
        return alpha, 0
    largest = max(len(c) for c in comps)
    thresh = min(min_px, max(6, int(largest * min_ratio)))
    out = alpha.copy()
    removed = 0
    for c in comps:
        if len(c) < thresh:
            for cy, cx in c:
                out[cy, cx] = 0
            removed += 1
    return out, removed


def dilate(mask, radius):
    h, w = mask.shape
    pad = np.pad(mask, radius, mode="constant", constant_values=False)
    out = np.zeros_like(mask)
    for dy in range(-radius, radius + 1):
        for dx in range(-radius, radius + 1):
            if dy * dy + dx * dx <= radius * radius + 1:
                out |= pad[radius + dy:radius + dy + h, radius + dx:radius + dx + w]
    return out


def box_sum(a, r):
    """Sum over (2r+1)^2 window via integral image; a float array 2D or 3D."""
    if a.ndim == 2:
        a = a[:, :, None]
        squeeze = True
    else:
        squeeze = False
    h, w, c = a.shape
    p = np.pad(a, ((r + 1, r), (r + 1, r), (0, 0)), mode="constant")
    ii = p.cumsum(0).cumsum(1)
    out = (ii[2 * r + 1:, 2 * r + 1:] - ii[:-2 * r - 1, 2 * r + 1:]
           - ii[2 * r + 1:, :-2 * r - 1] + ii[:-2 * r - 1, :-2 * r - 1])
    return out[:, :, 0] if squeeze else out


# ---------------------------------------------------------------- repairs
def repair_front_sunglasses(im):
    """Rebuild missing right lens if the right half of the canvas is empty."""
    A = np.array(im.convert("RGBA")).astype(np.float32)
    h, w = A.shape[:2]
    if w != 98 or h != 40:
        return im, False
    right_alpha = A[:, w // 2 + 3:, 3].max()
    left_alpha = A[:, :w // 2 - 3, 3].max()
    if not (right_alpha == 0 and left_alpha > 0):
        return im, False
    M = A[:, ::-1, :].copy()
    out = A.copy()
    out[:, w // 2:, :] = M[:, w // 2:, :]
    # bridge between the two inner stubs (left stub ends at x=45, mirrored at x=52)
    S = 8
    big = Image.new("L", (w * S, h * S), 0)
    d = ImageDraw.Draw(big)
    top, bot = [], []
    for i in range(81):
        x = 44.5 + (53.5 - 44.5) * i / 80.0
        u = (x - 49.0) / 4.5
        yc = 15.3 - 0.6 * (1 - u * u)
        top.append((x * S, (yc - 1.15) * S))
        bot.append((x * S, (yc + 1.15) * S))
    d.polygon(top + bot[::-1], fill=255)
    ba = np.array(big.resize((w, h), Image.LANCZOS)).astype(np.float32) / 255.0
    frame = np.array([100.0, 80.0, 69.0], np.float32)
    oa = out[:, :, 3] / 255.0
    na = oa + ba * (1 - oa)
    rgb = (out[:, :, :3] * oa[:, :, None] + frame * (ba * (1 - oa))[:, :, None]) / np.maximum(na, 1e-6)[:, :, None]
    res = np.concatenate([rgb, (na * 255.0)[:, :, None]], axis=2)
    res = np.clip(res + 0.5, 0, 255).astype(np.uint8)
    res[res[:, :, 3] <= 8] = 0
    return Image.fromarray(res, "RGBA"), True


def repair_side_plaid_nubbin(im):
    """Erase the stray red nubbin (top-left, x 16..28, y 3..10) if present."""
    A = np.array(im.convert("RGBA")).copy()
    h, w = A.shape[:2]
    if (w, h) != (156, 103):
        return im, False
    zone = A[3:10, 16:29, 3]
    if (zone > 128).sum() < 40:
        return im, False
    A[3:10, 14:31, :] = 0
    # stem at row 10, x 20..24 (scarf top edge starts at row 11)
    A[10, 19:26, :] = 0
    return Image.fromarray(A, "RGBA"), True


# ---------------------------------------------------------------- cleanup
def clean_rgba(im, rel="", erode_px=0.6):
    arr = np.array(im.convert("RGBA"))
    h, w = arr.shape[:2]
    rgb = arr[:, :, :3].astype(np.float32)
    a = arr[:, :, 3].copy()
    is_yellow = rel in YELLOW_ITEMS
    is_white = rel in WHITE_ITEMS

    # Stage 1
    a[a <= 20] = 0
    a, removed = remove_tiny_islands(a)

    # Stage 2: 4x supersampled smoothing + slight inward trim
    a_hi = Image.fromarray(a, "L").resize((w * 4, h * 4), Image.BICUBIC)
    a_hi = a_hi.filter(ImageFilter.GaussianBlur(radius=1.5))
    ah = np.array(a_hi, dtype=np.float32) / 255.0
    lo = 0.30 + erode_px * 0.24
    hi = min(0.95, lo + 0.30)
    ah = np.clip((ah - lo) / max(1e-4, hi - lo), 0.0, 1.0)
    ah = ah * ah * (3.0 - 2.0 * ah)
    a_clean = np.array(Image.fromarray((ah * 255.0 + 0.5).astype(np.uint8), "L").resize((w, h), Image.LANCZOS), dtype=np.uint8)
    a_clean[a_clean <= 20] = 0

    # Stage 3: colour decontamination
    r, g, b = rgb[:, :, 0], rgb[:, :, 1], rgb[:, :, 2]
    mx = np.maximum(np.maximum(r, g), b)
    mn = np.minimum(np.minimum(r, g), b)
    sat = (mx - mn) / np.maximum(mx, 1.0)
    bg = a_clean == 0
    near2 = dilate(bg, 2)
    near3 = dilate(bg, 3)

    yellow_spill = (not is_yellow) & (r > 135) & (g > 95) & ((r - b) > 38) & ((g - b) > 18) & ((r - g) < 85)
    light = (r > 185) & (g > 185) & (b > 185) & (sat < 0.20)
    if is_white:
        light_bad = np.zeros_like(light)
    else:
        light_bad = light.copy()
        if "beanie" in rel:
            # protect the cream pom-pom: light pixels that belong to a large light region
            light_solid = light & (a >= 200)
            dens = box_sum(light_solid.astype(np.float32), 4)
            pom = dilate(dens > 25, 3)
            light_bad &= ~pom
    # grey matte remnants: neutral mid-grey on a ring whose interior is saturated/coloured
    contam = near3 & (a > 0) & (yellow_spill | light_bad)

    # source of clean colour: solid interior pixels (>=2px from background), not contaminated
    interior = (a >= 230) & (~near2) & (~contam)
    if interior.sum() < 10:
        interior = (a >= 200) & (~contam)

    # pull-push: iteratively fill colours outward from interior (premultiplied average)
    col = rgb.copy()
    known = interior.copy()
    for it in range(12):
        unknown = ~known
        if not unknown.any():
            break
        kf = known.astype(np.float32)
        for rad in (1, 2, 4):
            wsum = box_sum(kf, rad)
            csum = box_sum(col * kf[:, :, None], rad)
            fill = unknown & (wsum > 0)
            if fill.any():
                col[fill] = csum[fill] / wsum[fill][:, None]
                known = known | fill
                unknown = ~known
            if not unknown.any():
                break

    semi = (a_clean > 0) & (a_clean < 250)
    replace = semi | contam | ((a_clean > 0) & near2 & (a < 250))
    out_rgb = np.where(replace[:, :, None], col, rgb)
    # for semi pixels, blend: keep original only if it is close to the interior colour
    out_rgb = np.clip(out_rgb + 0.5, 0, 255).astype(np.uint8)
    out_rgb[a_clean == 0] = 0
    return Image.fromarray(np.dstack([out_rgb, a_clean]), "RGBA"), removed


def process(src_dir, dst_dir, rel, repair=True):
    im = Image.open(os.path.join(src_dir, rel)).convert("RGBA")
    size0 = im.size
    notes = []
    if repair and rel == "sprites/sunglasses.png":
        im, done = repair_front_sunglasses(im)
        notes.append("sunglasses_restored" if done else "sunglasses_ok")
    if repair and rel == "wear_side/plaid_scarf.png":
        im, done = repair_side_plaid_nubbin(im)
        notes.append("nubbin_removed" if done else "nubbin_absent")
    out, removed = clean_rgba(im, rel)
    assert out.size == size0
    dst = os.path.join(dst_dir, rel)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    out.save(dst)
    return size0, removed, notes


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", required=True)
    ap.add_argument("--dst", required=True)
    ap.add_argument("--only", nargs="*", default=None)
    ap.add_argument("--no-repair", action="store_true")
    args = ap.parse_args()
    rels = args.only if args.only else WORN_16
    for rel in rels:
        size0, removed, notes = process(args.src, args.dst, rel, repair=not args.no_repair)
        print(f"{rel:28s} {size0[0]}x{size0[1]} islands_removed={removed} {' '.join(notes)}")


if __name__ == "__main__":
    main()
