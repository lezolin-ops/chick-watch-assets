#!/usr/bin/env python3
"""
Ingest raw Stage 3 Battle Hawk (青岚战鹰) keyframes from docs/design/battle/stage3_raw_inbox/
into docs/design/battle/assets_archive/raw_masters/ with analytical zero-halo white-matte cutout.

Usage:
  python3 ingest_stage3_inbox.py [--inbox PATH] [--check]

Accepted filenames in inbox (case-insensitive, .png/.jpg/.jpeg/.webp):
  - stage3_hawk_<key>.<ext>
  - <key>.<ext>
  - <1..15>.<ext> or <01..15>.<ext> (matching STAGE3_ART_HANDOFF.md order)
"""
import argparse
import hashlib
import json
import os
import shutil
from collections import deque
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT_DIR = Path(__file__).resolve().parent
BATTLE_DIR = OUT_DIR.parents[1]
RAW_DIR = OUT_DIR.parent / "raw_masters"
ORIG_DIR = RAW_DIR / "originals"
DEFAULT_INBOX = BATTLE_DIR / "stage3_raw_inbox"

EXPECTED_KEYS = [
    ("crouch_attack", 1),
    ("attack_1", 2),
    ("attack_2", 3),
    ("attack_3", 4),
    ("attack_4", 5),
    ("attack_5", 6),
    ("guard_1", 7),
    ("guard_2", 8),
    ("guard_3", 9),
    ("crouch_ultimate", 10),
    ("ultimate_1", 11),
    ("ultimate_2", 12),
    ("ultimate_3", 13),
    ("ultimate_4", 14),
    ("ultimate_5", 15),
]
EXTS = (".png", ".jpg", ".jpeg", ".webp")


def propagate_color(rgb: np.ndarray, known: np.ndarray, steps: int = 14):
    h, w, _ = rgb.shape
    cur = rgb.astype(np.float32).copy()
    ok = known.copy()
    for _ in range(steps):
        if ok.all():
            break
        acc = np.zeros_like(cur)
        cnt = np.zeros((h, w), dtype=np.float32)
        for dy, dx, wt in [
            (-1, 0, 1.0), (1, 0, 1.0), (0, -1, 1.0), (0, 1, 1.0),
            (-1, -1, 0.7), (-1, 1, 0.7), (1, -1, 0.7), (1, 1, 0.7),
        ]:
            sy0 = max(0, -dy); sy1 = min(h, h - dy)
            sx0 = max(0, -dx); sx1 = min(w, w - dx)
            ty0 = max(0, dy);  ty1 = min(h, h + dy)
            tx0 = max(0, dx);  tx1 = min(w, w + dx)
            m = ok[sy0:sy1, sx0:sx1]
            acc[ty0:ty1, tx0:tx1] += cur[sy0:sy1, sx0:sx1] * (m[..., None] * wt)
            cnt[ty0:ty1, tx0:tx1] += m * wt
        fill = (~ok) & (cnt > 0)
        if not fill.any():
            break
        cur[fill] = acc[fill] / cnt[fill, None]
        ok[fill] = True
    return cur, ok


def flood_exterior_white(rgb: np.ndarray) -> np.ndarray:
    h, w, _ = rgb.shape
    r, g, b = rgb[:, :, 0].astype(int), rgb[:, :, 1].astype(int), rgb[:, :, 2].astype(int)
    minc = np.minimum(np.minimum(r, g), b)
    maxc = np.maximum(np.maximum(r, g), b)
    sat = maxc - minc
    is_bg_cand = (minc >= 230) & (sat <= 24)

    visited = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        if is_bg_cand[0, x]:
            visited[0, x] = True; q.append((0, x))
        if is_bg_cand[h - 1, x]:
            visited[h - 1, x] = True; q.append((h - 1, x))
    for y in range(1, h - 1):
        if is_bg_cand[y, 0]:
            visited[y, 0] = True; q.append((y, 0))
        if is_bg_cand[y, w - 1]:
            visited[y, w - 1] = True; q.append((y, w - 1))

    while q:
        y, x = q.popleft()
        for ny, nx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
            if 0 <= ny < h and 0 <= nx < w and not visited[ny, nx] and is_bg_cand[ny, nx]:
                visited[ny, nx] = True
                q.append((ny, nx))
    return visited


def keep_largest_component(a_u8: np.ndarray) -> np.ndarray:
    h, w = a_u8.shape
    mask = a_u8 > 0
    if not mask.any():
        return a_u8
    vis = np.zeros_like(mask)
    best_mask = None
    best_sz = 0
    ys, xs = np.where(mask)
    for y0, x0 in zip(ys.tolist(), xs.tolist()):
        if vis[y0, x0]:
            continue
        q = deque([(y0, x0)])
        vis[y0, x0] = True
        pts = [(y0, x0)]
        while q:
            y, x = q.popleft()
            for ny, nx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
                if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not vis[ny, nx]:
                    vis[ny, nx] = True
                    q.append((ny, nx))
                    pts.append((ny, nx))
        if len(pts) > best_sz:
            best_sz = len(pts)
            best_mask = pts
    keep = np.zeros_like(mask)
    if best_mask:
        ky, kx = zip(*best_mask)
        keep[np.array(ky), np.array(kx)] = True
    out = a_u8.copy()
    out[~keep] = 0
    return out


def cutout_to_1024_rgba(im: Image.Image) -> Image.Image:
    """Cut out pure white background (or clean existing RGBA) and normalize to 1024x1024 RGBA."""
    # Preserve native resolution if already 1024x1024; otherwise fit cleanly inside 1024x1024
    if im.size != (1024, 1024):
        w, h = im.size
        scale = min(1024.0 / w, 1024.0 / h)
        nw, nh = max(1, int(round(w * scale))), max(1, int(round(h * scale)))
        im_r = im.resize((nw, nh), Image.Resampling.LANCZOS)
        if im.mode == "RGBA":
            canvas = Image.new("RGBA", (1024, 1024), (0, 0, 0, 0))
            canvas.paste(im_r, ((1024 - nw) // 2, (1024 - nh) // 2))
            im = canvas
        else:
            canvas = Image.new("RGB", (1024, 1024), (255, 255, 255))
            canvas.paste(im_r.convert("RGB"), ((1024 - nw) // 2, (1024 - nh) // 2))
            im = canvas

    # Check if already transparent RGBA
    if im.mode == "RGBA":
        arr = np.array(im)
        if (arr[:, :, 3] == 0).mean() > 0.10:
            a_u8 = arr[:, :, 3].copy()
            rgb_u8 = arr[:, :, :3].copy()
            a_u8[a_u8 < 6] = 0
            a_u8 = keep_largest_component(a_u8)
            rgb_f = rgb_u8.astype(np.float32)
            neutral_halo = (a_u8 > 0) & (a_u8 < 245) & (rgb_f.min(2) > 165) & ((rgb_f.max(2) - rgb_f.min(2)) < 55)
            if neutral_halo.any():
                k2 = (a_u8 >= 245) & (~neutral_halo)
                r2, o2 = propagate_color(rgb_f, k2, steps=12)
                use = neutral_halo & o2
                rgb_u8[use] = np.uint8(np.clip(r2[use], 0, 255))
                a_u8[neutral_halo & (~o2)] = 0
            rgb_u8[a_u8 == 0] = 0
            return Image.fromarray(np.dstack([rgb_u8, a_u8]), "RGBA")

    rgb = np.asarray(im.convert("RGB"), dtype=np.float32)
    bg = flood_exterior_white(rgb)
    fg = ~bg

    bg_u8 = Image.fromarray(bg.astype(np.uint8) * 255)
    near_bg_1 = np.asarray(bg_u8.filter(ImageFilter.MaxFilter(3))) > 0
    near_bg_2 = np.asarray(bg_u8.filter(ImageFilter.MaxFilter(5))) > 0
    near_bg_3 = np.asarray(bg_u8.filter(ImageFilter.MaxFilter(7))) > 0

    lum = rgb.mean(axis=2)
    sat = rgb.max(axis=2) - rgb.min(axis=2)
    solid_core = fg & (~near_bg_2)
    dark_ink = fg & (lum < 115)
    known = solid_core | dark_ink
    ref_rgb, ok = propagate_color(rgb, known, steps=12)

    alpha = np.where(fg, 1.0, 0.0).astype(np.float32)
    out_rgb = rgb.copy()

    rim = fg & near_bg_3 & (~dark_ink)
    ref_lum = ref_rgb.mean(axis=2)
    est_a = np.clip((255.0 - lum) / np.maximum(255.0 - ref_lum, 30.0), 0.0, 1.0)
    whiter_than_ref = rim & (lum > ref_lum + 18.0) & (sat < 45.0)
    aa_zone = (fg & near_bg_1 & (lum > 105.0)) | whiter_than_ref
    alpha[aa_zone] = np.minimum(alpha[aa_zone], est_a[aa_zone])

    recolor = (alpha > 0.0) & ((alpha < 0.98) | whiter_than_ref) & ok
    out_rgb[recolor] = ref_rgb[recolor]

    a_u8 = np.uint8(np.clip(alpha * 255.0 + 0.5, 0, 255))
    rgb_u8 = np.uint8(np.clip(out_rgb + 0.5, 0, 255))
    a_u8[a_u8 < 6] = 0
    a_u8 = keep_largest_component(a_u8)

    rgb_f = rgb_u8.astype(np.float32)
    neutral_halo = (a_u8 > 0) & (a_u8 < 245) & (rgb_f.min(2) > 165) & ((rgb_f.max(2) - rgb_f.min(2)) < 55)
    if neutral_halo.any():
        k2 = (a_u8 >= 245) & (~neutral_halo)
        r2, o2 = propagate_color(rgb_f, k2, steps=12)
        use = neutral_halo & o2
        rgb_u8[use] = np.uint8(np.clip(r2[use], 0, 255))
        a_u8[neutral_halo & (~o2)] = 0

    rgb_u8[a_u8 == 0] = 0
    return Image.fromarray(np.dstack([rgb_u8, a_u8]), "RGBA")


def find_inbox_file(inbox: Path, key: str, idx: int):
    if not inbox.exists():
        return None
    files = {p.name.lower(): p for p in inbox.iterdir() if p.is_file()}
    candidates = [
        f"stage3_hawk_{key}",
        f"stage3_hawk_{key}_raw",
        key,
        f"{idx:02d}_{key}",
        f"{idx}_{key}",
        f"{idx:02d}",
        f"{idx}",
    ]
    for stem in candidates:
        for ext in EXTS:
            p = files.get((stem + ext).lower())
            if p is not None:
                return p
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--inbox", type=Path, default=DEFAULT_INBOX)
    ap.add_argument("--check", action="store_true", help="Only report found/missing inbox files without writing")
    args = ap.parse_args()

    found = []
    missing = []
    for key, idx in EXPECTED_KEYS:
        p = find_inbox_file(args.inbox, key, idx)
        if p is not None:
            found.append((key, idx, p))
        else:
            missing.append((key, idx))

    print(f"Inbox: {args.inbox} | found={len(found)}/15 | missing={len(missing)}/15")
    for key, idx, p in found:
        print(f"  [OK]   #{idx:02d} {key:18s} <- {p.name}")
    for key, idx in missing:
        print(f"  [MISS] #{idx:02d} {key:18s}")

    if args.check or not found:
        return

    os.makedirs(ORIG_DIR, exist_ok=True)
    mpath = RAW_DIR / "stage3_hawk_manifest.json"
    manifest = json.load(open(mpath)) if mpath.exists() else {}

    for key, idx, src_path in found:
        name = f"stage3_hawk_{key}_raw"
        orig_dst = ORIG_DIR / f"{name}_original{src_path.suffix.lower()}"
        shutil.copy2(src_path, orig_dst)

        im = Image.open(src_path)
        rgba = cutout_to_1024_rgba(im)
        out_path = RAW_DIR / f"{name}.png"
        rgba.save(out_path, optimize=True)

        bb = rgba.getchannel("A").getbbox()
        arr = np.array(rgba)
        a = arr[:, :, 3]
        rgb = arr[:, :, :3].astype(int)
        nz = int(((a == 0) & (rgb.max(2) > 0)).sum())
        halo = int(((a > 0) & (a < 245) & (rgb.min(2) > 175) & ((rgb.max(2) - rgb.min(2)) < 35)).sum())
        print(f"  -> archived {name}.png bbox={bb} nz_trans={nz} neutral_semi={halo}")

        manifest[name] = {
            "path": f"docs/design/battle/assets_archive/raw_masters/{name}.png",
            "original_copy": f"docs/design/battle/assets_archive/raw_masters/originals/{orig_dst.name}",
            "native_bbox": list(bb),
            "content_size": [bb[2] - bb[0], bb[3] - bb[1]],
            "archive_size": list(rgba.size),
            "resampled": im.size != (1024, 1024),
            "sha256": hashlib.sha256(open(out_path, "rb").read()).hexdigest(),
            "used_by": manifest.get(name, {}).get("used_by", []),
        }

    with open(mpath, "w") as f:
        json.dump(manifest, f, indent=2)
    print(f"Updated manifest: {mpath}")


if __name__ == "__main__":
    main()
