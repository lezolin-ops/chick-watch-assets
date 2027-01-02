#!/usr/bin/env python3
"""
Build Stage 3 Battle Hawk (青岚战鹰) 2x HD masters (horizontal 8f strip + 2x4 Canvas grid),
1x watch strips, and Canvas upload sheets from archived 1024x1024 RGBA raw masters.

Step 1 scope: stage3_idle_8f (seamless 8-frame breathing + multi-zone Disney follow-through + blink).
"""
import json
import math
import os
from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter

OUT_DIR = Path(__file__).resolve().parent
RAW_DIR = OUT_DIR.parent / "raw_masters"
WATCH_DIR = OUT_DIR / "watch_1x"
REPO_ROOT = OUT_DIR.parents[4]
CANVAS_DIR = REPO_ROOT / "docs" / "battle_canvas_assets"

MARGIN = 14
BASE = 304  # exclusive bottom; grounded foot_y = 303 (matches Stage 2 benchmark)


def clean(im: Image.Image, threshold: int = 3) -> Image.Image:
    a = np.array(im.convert("RGBA"))
    a[a[:, :, 3] < threshold] = 0
    a[a[:, :, 3] == 0, :3] = 0
    return Image.fromarray(a, "RGBA")


def propagate_color(rgb: np.ndarray, known: np.ndarray, steps: int = 12):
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


def defringe(im: Image.Image) -> Image.Image:
    a = np.array(im.convert("RGBA"))
    rgb = a[:, :, :3].astype(np.float32)
    al = a[:, :, 3]
    neutral = (al > 0) & (al < 245) & (rgb.min(2) > 170) & ((rgb.max(2) - rgb.min(2)) < 55)
    pale = (al > 0) & (al < 220) & (rgb[:, :, 0] > 195) & (rgb[:, :, 1] > 195) & (rgb[:, :, 2] > 195)
    bad = neutral | pale
    if bad.any():
        known = (al >= 245) & (~bad)
        ref, ok = propagate_color(rgb, known, 12)
        use = bad & ok
        a[use, :3] = np.uint8(np.clip(ref[use], 0, 255))
        a[bad & (~ok)] = 0
    return clean(Image.fromarray(a, "RGBA"))


def resize_premul(im: Image.Image, size) -> Image.Image:
    size = (int(round(size[0])), int(round(size[1])))
    a = np.asarray(im.convert("RGBA"), dtype=np.float32) / 255.0
    al = a[:, :, 3]

    def rs(ch):
        return np.asarray(
            Image.fromarray(np.ascontiguousarray(ch, dtype=np.float32), "F").resize(
                size, Image.Resampling.LANCZOS
            )
        )

    A = np.clip(rs(al), 0.0, 1.0)
    P = np.stack([rs(a[:, :, c] * al) for c in range(3)], axis=2)
    rgb = np.clip(P / np.maximum(A[:, :, None], 1e-6), 0.0, 1.0)
    out = np.dstack([rgb, A])
    return clean(Image.fromarray(np.uint8(np.clip(out, 0.0, 1.0) * 255.0 + 0.5), "RGBA"))


def smoothstep(e0: float, e1: float, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def sample_bilinear(arr: np.ndarray, sx: np.ndarray, sy: np.ndarray) -> np.ndarray:
    h, w = arr.shape[:2]
    x0 = np.floor(sx).astype(np.int32)
    y0 = np.floor(sy).astype(np.int32)
    fx = (sx - x0)[..., None]
    fy = (sy - y0)[..., None]

    def get(x, y):
        valid = (x >= 0) & (x < w) & (y >= 0) & (y < h)
        p = arr[np.clip(y, 0, h - 1), np.clip(x, 0, w - 1)]
        return p * valid[..., None]

    return (
        get(x0, y0) * (1.0 - fx) * (1.0 - fy)
        + get(x0 + 1, y0) * fx * (1.0 - fy)
        + get(x0, y0 + 1) * (1.0 - fx) * fy
        + get(x0 + 1, y0 + 1) * fx * fy
    )


def breath_curve(f: float) -> float:
    """Smooth C-infinity period-8 asymmetric breathing curve in [0, 1]."""
    phi = 2.0 * math.pi * (f - 3.15) / 8.0
    v = 0.50 + 0.48 * math.cos(phi) - 0.08 * math.sin(2.0 * phi) + 0.03 * math.cos(2.0 * phi)
    return max(0.0, min(1.0, (v - 0.02) / 0.99))


def wind_curve(f: float) -> float:
    """Gentle continuous period-8 wind ripple in [-1, 1] for crest and tail tips."""
    phi = 2.0 * math.pi * (f - 1.2) / 8.0
    return math.sin(phi) + 0.25 * math.sin(2.0 * phi + 0.7)


def build_idle_8f():
    frame_sources = ["idle", "idle", "idle", "idle", "idle", "blink_half", "blink", "idle"]
    masters = {}
    for k in ("idle", "blink_half", "blink"):
        im = Image.open(RAW_DIR / f"stage3_hawk_{k}_raw.png").convert("RGBA")
        arr = np.asarray(im, dtype=np.float32) / 255.0
        arr[:, :, :3] *= arr[:, :, 3:4]
        masters[k] = arr

    yy, xx = np.mgrid[:1024, :1024].astype(np.float32)

    right_leg_side = smoothstep(500.0, 560.0, xx)
    ankle_y = 812.0 * (1.0 - right_leg_side) + 792.0 * right_leg_side
    pelvis_y = 665.0
    body_w = 1.0 - smoothstep(pelvis_y, ankle_y, yy)

    chest_w = (
        smoothstep(540.0, 650.0, xx)
        * (1.0 - smoothstep(750.0, 810.0, xx))
        * smoothstep(380.0, 460.0, yy)
        * (1.0 - smoothstep(590.0, 670.0, yy))
    )

    head_w = (1.0 - smoothstep(355.0, 445.0, yy)) * smoothstep(505.0, 565.0, xx)

    crest_dist = np.hypot(xx - 680.0, yy - 255.0)
    crest_w = (
        (1.0 - smoothstep(245.0, 298.0, yy))
        * smoothstep(465.0, 515.0, xx)
        * (1.0 - smoothstep(705.0, 748.0, xx))
        * smoothstep(30.0, 115.0, crest_dist)
    )

    wing_dist = np.hypot(xx - 548.0, yy - 492.0)
    not_crest = 1.0 - ((1.0 - smoothstep(275.0, 320.0, yy)) * smoothstep(450.0, 500.0, xx))
    wing_base_w = (
        (1.0 - smoothstep(495.0, 565.0, xx))
        * (1.0 - smoothstep(575.0, 622.0, yy))
        * not_crest
        * smoothstep(35.0, 130.0, wing_dist)
    )
    wing_tip_w = wing_base_w * smoothstep(190.0, 410.0, wing_dist)

    far_wing_w = (
        smoothstep(685.0, 730.0, xx)
        * smoothstep(455.0, 505.0, yy)
        * (1.0 - smoothstep(665.0, 710.0, yy))
    )

    tail_dist = np.hypot(xx - 425.0, yy - 660.0)
    tail_w = (
        (1.0 - smoothstep(390.0, 445.0, xx))
        * smoothstep(608.0, 650.0, yy)
        * (1.0 - smoothstep(848.0, 888.0, yy))
        * smoothstep(25.0, 105.0, tail_dist)
    )
    tail_tip_w = tail_w * smoothstep(125.0, 265.0, tail_dist)

    REF_TOP = 67.0
    REF_BOTTOM = 980.0
    REF_LEFT = 93.0
    REF_RIGHT = 813.0
    SCALE = 276.0 / (REF_BOTTOM - REF_TOP)
    CELL_CX_OF_BBOX = 151.0
    MASTER_CX_OF_BBOX = 0.5 * (REF_LEFT + REF_RIGHT)

    SS = 2
    cy_ss, cx_ss = np.mgrid[: 320 * SS, : 320 * SS].astype(np.float32)
    cell_x = (cx_ss + 0.5) / SS
    cell_y = (cy_ss + 0.5) / SS
    mx_grid = (cell_x - CELL_CX_OF_BBOX) / SCALE + MASTER_CX_OF_BBOX
    my_grid = (cell_y - float(BASE)) / SCALE + REF_BOTTOM

    frames_320 = []
    for f, src_key in enumerate(frame_sources):
        b_body = breath_curve(f)
        b_head = breath_curve(f - 0.45)
        b_wing = breath_curve(f - 0.75)
        b_wtip = breath_curve(f - 1.65)
        b_crest = breath_curve(f - 1.45)
        b_tail = breath_curve(f - 1.50)
        w_rip = wind_curve(f)

        ux = np.zeros_like(xx)
        uy = -20.0 * b_body * body_w

        ux += 7.5 * b_body * chest_w
        uy -= 2.5 * b_body * chest_w

        head_ang = math.radians(-2.2 * (b_head - 0.35))
        hx = xx - 645.0
        hy = yy - 420.0
        ca, sa = math.cos(head_ang), math.sin(head_ang)
        ux += ((ca * hx - sa * hy) - hx) * head_w
        uy += ((sa * hx + ca * hy) - hy) * head_w
        uy += -3.5 * (b_head - b_body) * head_w

        crest_ang = math.radians(-5.0 * (b_crest - 0.35) + 2.0 * w_rip)
        kx = xx - 680.0
        ky = yy - 255.0
        ck, sk = math.cos(crest_ang), math.sin(crest_ang)
        ux += ((ck * kx - sk * ky) - kx) * crest_w
        uy += ((sk * kx + ck * ky) - ky) * crest_w
        uy += (-4.0 * (b_crest - b_body) + 2.5 * w_rip) * crest_w * smoothstep(90.0, 210.0, crest_dist)

        wing_ang = math.radians(5.2 * (b_wing - 0.30))
        tip_ang = math.radians(4.8 * (b_wtip - b_wing) + 1.4 * w_rip)
        wx = xx - 548.0
        wy = yy - 492.0
        cw, sw = math.cos(wing_ang), math.sin(wing_ang)
        ux += ((cw * wx - sw * wy) - wx) * wing_base_w
        uy += ((sw * wx + cw * wy) - wy) * wing_base_w
        ct, st = math.cos(tip_ang), math.sin(tip_ang)
        ux += ((ct * wx - st * wy) - wx) * wing_tip_w
        uy += ((st * wx + ct * wy) - wy) * wing_tip_w

        ux += (6.5 * b_wing) * far_wing_w
        uy += (-5.0 * b_wing) * far_wing_w

        tail_ang = math.radians(-5.2 * (b_tail - 0.35) + 2.0 * wind_curve(f - 0.8))
        tx = xx - 425.0
        ty = yy - 660.0
        cl, sl = math.cos(tail_ang), math.sin(tail_ang)
        ux += ((cl * tx - sl * ty) - tx) * tail_w
        uy += ((sl * tx + cl * ty) - ty) * tail_w
        uy += (3.5 * wind_curve(f - 1.4)) * tail_tip_w

        lock = smoothstep(ankle_y - 4.0, ankle_y + 2.0, yy)
        ux *= (1.0 - lock)
        uy *= (1.0 - lock)

        sx = mx_grid.copy()
        sy = my_grid.copy()
        for _ in range(2):
            u_x_s = sample_bilinear(ux[..., None], sx, sy)[..., 0]
            u_y_s = sample_bilinear(uy[..., None], sx, sy)[..., 0]
            sx = mx_grid - u_x_s
            sy = my_grid - u_y_s

        p = sample_bilinear(masters[src_key], sx, sy)
        al = np.clip(p[:, :, 3:4], 0.0, 1.0)
        rgb = np.clip(p[:, :, :3] / np.maximum(al, 1e-6), 0.0, 1.0)
        im_640 = Image.fromarray(
            np.uint8(np.clip(np.concatenate([rgb, al], axis=2), 0.0, 1.0) * 255.0 + 0.5),
            "RGBA",
        )
        im_320 = defringe(resize_premul(im_640, (320, 320)))

        arr320 = np.array(im_320)
        arr320[BASE:] = 0
        a320 = arr320[:, :, 3]
        interior_crevice = (
            np.asarray(Image.fromarray(np.uint8(a320 > 32) * 255).filter(ImageFilter.MinFilter(7))) > 0
        ) & (a320 < 255)
        if interior_crevice.any():
            arr320[interior_crevice, 3] = 255
        arr320[arr320[:, :, 3] == 0, :3] = 0
        frames_320.append(clean(Image.fromarray(arr320, "RGBA")))

    return frames_320


def main():
    os.makedirs(WATCH_DIR, exist_ok=True)
    os.makedirs(CANVAS_DIR, exist_ok=True)

    frames = build_idle_8f()

    # 1. 2x HD 8-frame horizontal strip: 2560x320 (8 cols x 1 row of 320x320)
    strip_2x = Image.new("RGBA", (320 * 8, 320), (0, 0, 0, 0))
    # 2. 2x HD 2x4 Canvas grid: 640x1280 (matches stage2_idle_8f.png Canvas layout)
    grid_2x = Image.new("RGBA", (640, 320 * 4), (0, 0, 0, 0))
    # 3. 1x Watch horizontal strip: 1280x160 (8 cols x 1 row of 160x160)
    strip_1x = Image.new("RGBA", (160 * 8, 160), (0, 0, 0, 0))

    for i, fr in enumerate(frames):
        fr = clean(fr)
        strip_2x.paste(fr, (i * 320, 0))
        grid_2x.paste(fr, ((i % 2) * 320, (i // 2) * 320))
        fr_1x = defringe(resize_premul(fr, (160, 160)))
        a1 = np.array(fr_1x)
        a1[152:] = 0
        a1[a1[:, :, 3] == 0, :3] = 0
        strip_1x.paste(clean(Image.fromarray(a1, "RGBA")), (i * 160, 0))

    strip_2x_path = OUT_DIR / "stage3_idle_8f.png"
    grid_2x_path = OUT_DIR / "stage3_idle_8f_2x.png"
    canvas_path = CANVAS_DIR / "stage3_idle_8f.png"
    watch_1x_path = WATCH_DIR / "stage3_idle_8f_1x.png"

    strip_2x.save(strip_2x_path, optimize=True)
    grid_2x.save(grid_2x_path, optimize=True)
    grid_2x.save(canvas_path, optimize=True)
    strip_1x.save(watch_1x_path, optimize=True)

    layout = {
        "stage3_idle_8f": {
            "horizontal_2x": {
                "path": "stage3_idle_8f.png",
                "cols": 8,
                "rows": 1,
                "cell": [320, 320],
            },
            "canvas_grid_2x": {
                "path": "stage3_idle_8f_2x.png",
                "canvas_asset": "docs/battle_canvas_assets/stage3_idle_8f.png",
                "cols": 2,
                "rows": 4,
                "cell": [320, 320],
            },
            "watch_1x": {
                "path": "watch_1x/stage3_idle_8f_1x.png",
                "cols": 8,
                "rows": 1,
                "cell": [160, 160],
            },
            "baseline_2x": 303,
            "baseline_1x": 151,
        }
    }
    with open(OUT_DIR / "stage3_hawk_layout.json", "w") as f:
        json.dump(layout, f, indent=2)

    mpath = RAW_DIR / "stage3_hawk_manifest.json"
    if mpath.exists():
        manifest = json.load(open(mpath))
        frame_sources = ["idle", "idle", "idle", "idle", "idle", "blink_half", "blink", "idle"]
        for k in ("idle", "blink_half", "blink"):
            manifest[f"stage3_hawk_{k}_raw"]["used_by"] = []
        for i, k in enumerate(frame_sources):
            manifest[f"stage3_hawk_{k}_raw"]["used_by"].append(f"stage3_idle_8f:f{i}")
        with open(mpath, "w") as f:
            json.dump(manifest, f, indent=2)

    print(f"Built {strip_2x_path}: {strip_2x.size}")
    print(f"Built {grid_2x_path}: {grid_2x.size}")
    print(f"Built {canvas_path}: {grid_2x.size}")
    print(f"Built {watch_1x_path}: {strip_1x.size}")


if __name__ == "__main__":
    main()
