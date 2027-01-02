#!/usr/bin/env python3
"""
Build Stage 3 Battle Hawk (青岚战鹰) 2x HD masters (horizontal strips + 2x Canvas grids),
1x watch strips, and Canvas upload sheets from archived 1024x1024 RGBA raw masters.

Automatically builds:
  - stage3_idle_8f: Pure open-eye 8-frame seamless breathing cycle with enhanced follow-through
  - stage3_blink_2f: Standalone 2-frame eye-blink strip (half-blink, full-blink)
  - stage3_vfx_gale_slash_4f: 4-frame cyan-blue & gold gale-thunder slash VFX
  - stage3_attack_6f: 6-frame attack (built automatically when crouch_attack + attack_1..5 exist)
  - stage3_guard_4f: 4-frame feather-shield guard (built automatically when crouch_attack + guard_1..3 exist)
  - stage3_ultimate_6f: 6-frame Gale Sky-Split Slash (built automatically when crouch_ultimate + ultimate_1..5 exist)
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


def solidify_crevices(im: Image.Image) -> Image.Image:
    arr = np.array(im.convert("RGBA"))
    a = arr[:, :, 3]
    interior_crevice = (
        np.asarray(Image.fromarray(np.uint8(a > 32) * 255).filter(ImageFilter.MinFilter(7))) > 0
    ) & (a < 255)
    if interior_crevice.any():
        arr[interior_crevice, 3] = 255
    arr[arr[:, :, 3] == 0, :3] = 0
    return clean(Image.fromarray(arr, "RGBA"))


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
    phi = 2.0 * math.pi * (f - 3.15) / 8.0
    v = 0.50 + 0.48 * math.cos(phi) - 0.08 * math.sin(2.0 * phi) + 0.03 * math.cos(2.0 * phi)
    return max(0.0, min(1.0, (v - 0.02) / 0.99))


def wind_curve(f: float) -> float:
    phi = 2.0 * math.pi * (f - 1.2) / 8.0
    return math.sin(phi) + 0.25 * math.sin(2.0 * phi + 0.7)


def render_idle_pose(masters, src_key: str, f: float, rig) -> Image.Image:
    xx, yy = rig["xx"], rig["yy"]
    b_body = breath_curve(f)
    b_head = breath_curve(f - 0.45)
    b_wing = breath_curve(f - 0.75)
    b_wtip = breath_curve(f - 1.65)
    b_crest = breath_curve(f - 1.45)
    b_tail = breath_curve(f - 1.50)
    w_rip = wind_curve(f)

    ux = np.zeros_like(xx)
    uy = -26.5 * b_body * rig["body_w"]

    ux += 10.5 * b_body * rig["chest_w"]
    uy -= 3.5 * b_body * rig["chest_w"]

    head_ang = math.radians(-2.8 * (b_head - 0.35))
    hx = xx - 645.0; hy = yy - 420.0
    ca, sa = math.cos(head_ang), math.sin(head_ang)
    ux += ((ca * hx - sa * hy) - hx) * rig["head_w"]
    uy += ((sa * hx + ca * hy) - hy) * rig["head_w"]
    uy += -4.5 * (b_head - b_body) * rig["head_w"]

    crest_ang = math.radians(-6.5 * (b_crest - 0.35) + 2.5 * w_rip)
    kx = xx - 680.0; ky = yy - 255.0
    ck, sk = math.cos(crest_ang), math.sin(crest_ang)
    ux += ((ck * kx - sk * ky) - kx) * rig["crest_w"]
    uy += ((sk * kx + ck * ky) - ky) * rig["crest_w"]
    uy += (-5.5 * (b_crest - b_body) + 3.2 * w_rip) * rig["crest_w"] * rig["crest_tip_s"]

    wing_ang = math.radians(7.0 * (b_wing - 0.30))
    tip_ang = math.radians(6.2 * (b_wtip - b_wing) + 1.8 * w_rip)
    wx = xx - 548.0; wy = yy - 492.0
    cw, sw = math.cos(wing_ang), math.sin(wing_ang)
    ux += ((cw * wx - sw * wy) - wx) * rig["wing_base_w"]
    uy += ((sw * wx + cw * wy) - wy) * rig["wing_base_w"]
    ct, st = math.cos(tip_ang), math.sin(tip_ang)
    ux += ((ct * wx - st * wy) - wx) * rig["wing_tip_w"]
    uy += ((st * wx + ct * wy) - wy) * rig["wing_tip_w"]

    ux += (8.5 * b_wing) * rig["far_wing_w"]
    uy += (-6.5 * b_wing) * rig["far_wing_w"]

    tail_ang = math.radians(-6.8 * (b_tail - 0.35) + 2.6 * wind_curve(f - 0.8))
    tx = xx - 425.0; ty = yy - 660.0
    cl, sl = math.cos(tail_ang), math.sin(tail_ang)
    ux += ((cl * tx - sl * ty) - tx) * rig["tail_w"]
    uy += ((sl * tx + cl * ty) - ty) * rig["tail_w"]
    uy += (4.5 * wind_curve(f - 1.4)) * rig["tail_tip_w"]

    ux *= (1.0 - rig["lock"])
    uy *= (1.0 - rig["lock"])

    mx_grid, my_grid = rig["mx_grid"], rig["my_grid"]
    sx, sy = mx_grid.copy(), my_grid.copy()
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
    return solidify_crevices(Image.fromarray(arr320, "RGBA"))


def prepare_idle_rig():
    yy, xx = np.mgrid[:1024, :1024].astype(np.float32)
    right_leg_side = smoothstep(500.0, 560.0, xx)
    ankle_y = 812.0 * (1.0 - right_leg_side) + 792.0 * right_leg_side
    body_w = 1.0 - smoothstep(665.0, ankle_y, yy)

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
    crest_tip_s = smoothstep(90.0, 210.0, crest_dist)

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
    lock = smoothstep(ankle_y - 4.0, ankle_y + 2.0, yy)

    REF_TOP, REF_BOTTOM, REF_LEFT, REF_RIGHT = 67.0, 980.0, 93.0, 813.0
    SCALE = 272.0 / (REF_BOTTOM - REF_TOP)
    CELL_CX_OF_BBOX = 152.0
    MASTER_CX_OF_BBOX = 0.5 * (REF_LEFT + REF_RIGHT)

    SS = 2
    cy_ss, cx_ss = np.mgrid[: 320 * SS, : 320 * SS].astype(np.float32)
    cell_x = (cx_ss + 0.5) / SS
    cell_y = (cy_ss + 0.5) / SS
    mx_grid = (cell_x - CELL_CX_OF_BBOX) / SCALE + MASTER_CX_OF_BBOX
    my_grid = (cell_y - float(BASE)) / SCALE + REF_BOTTOM

    return dict(
        xx=xx, yy=yy, body_w=body_w, chest_w=chest_w, head_w=head_w,
        crest_w=crest_w, crest_tip_s=crest_tip_s, wing_base_w=wing_base_w,
        wing_tip_w=wing_tip_w, far_wing_w=far_wing_w, tail_w=tail_w,
        tail_tip_w=tail_tip_w, lock=lock, mx_grid=mx_grid, my_grid=my_grid,
    )


def edge_fade(im: Image.Image, m: int = 12) -> Image.Image:
    a = np.array(im.convert("RGBA")).astype(np.float32)
    y, x = np.mgrid[:320, :320]
    d = np.minimum(np.minimum(x, 319 - x), np.minimum(y, 319 - y))
    a[:, :, 3] *= smoothstep(float(m - 1), float(m + 7), d)
    return clean(Image.fromarray(np.uint8(np.clip(a, 0, 255) + 0.5), "RGBA"), threshold=2)


def load_cropped_raw(key: str) -> Image.Image:
    im = Image.open(RAW_DIR / f"stage3_hawk_{key}_raw.png").convert("RGBA")
    bb = im.getchannel("A").getbbox()
    return im.crop(bb)


def place_in_cell(src: Image.Image, target_h: int, cx: int = 160, bottom: int = BASE, max_w: int = 320 - 2 * MARGIN) -> Image.Image:
    scale = min(target_h / src.height, max_w / src.width, (bottom - MARGIN) / src.height)
    w = max(1, int(round(src.width * scale)))
    h = max(1, int(round(src.height * scale)))
    small = resize_premul(src, (w, h))
    x = max(MARGIN, min(320 - MARGIN - w, int(round(cx - w / 2.0))))
    y = max(MARGIN, int(bottom - h))
    cell = Image.new("RGBA", (320, 320), (0, 0, 0, 0))
    cell.alpha_composite(small, (x, y))
    cell = defringe(cell)
    arr = np.array(cell)
    if bottom == BASE:
        arr[BASE:] = 0
    return solidify_crevices(Image.fromarray(arr, "RGBA"))


def pack_sheet(frames, name: str, cols_2x: int, rows_2x: int, grounded: bool = True, expected_baselines=None):
    count = len(frames)
    strip_2x = Image.new("RGBA", (320 * count, 320), (0, 0, 0, 0))
    grid_2x = Image.new("RGBA", (320 * cols_2x, 320 * rows_2x), (0, 0, 0, 0))
    strip_1x = Image.new("RGBA", (160 * count, 160), (0, 0, 0, 0))

    for i, fr in enumerate(frames):
        fr = clean(fr, threshold=2 if not grounded else 3)
        strip_2x.paste(fr, (i * 320, 0))
        grid_2x.paste(fr, ((i % cols_2x) * 320, (i // cols_2x) * 320))
        fr_1x = resize_premul(fr, (160, 160))
        if grounded and (expected_baselines is None or expected_baselines[i] == 303):
            fr_1x = defringe(fr_1x)
            a1 = np.array(fr_1x)
            a1[152:] = 0
            a1[a1[:, :, 3] == 0, :3] = 0
            fr_1x = clean(Image.fromarray(a1, "RGBA"))
        strip_1x.paste(fr_1x, (i * 160, 0))

    strip_2x_path = OUT_DIR / f"{name}.png"
    grid_2x_path = OUT_DIR / f"{name}_2x.png"
    canvas_path = CANVAS_DIR / f"{name}.png"
    watch_1x_path = WATCH_DIR / f"{name}_1x.png"

    strip_2x.save(strip_2x_path, optimize=True)
    if (cols_2x, rows_2x) != (count, 1):
        grid_2x.save(grid_2x_path, optimize=True)
        grid_2x.save(canvas_path, optimize=True)
    else:
        strip_2x.save(canvas_path, optimize=True)
    strip_1x.save(watch_1x_path, optimize=True)

    print(f"Built {name}: horizontal_2x={strip_2x.size}, canvas={grid_2x.size}, watch_1x={strip_1x.size}")
    return {
        "horizontal_2x": {"path": f"{name}.png", "cols": count, "rows": 1, "cell": [320, 320]},
        "canvas_grid_2x": {
            "path": f"{name}_2x.png" if (cols_2x, rows_2x) != (count, 1) else f"{name}.png",
            "canvas_asset": f"docs/battle_canvas_assets/{name}.png",
            "cols": cols_2x,
            "rows": rows_2x,
            "cell": [320, 320],
        },
        "watch_1x": {"path": f"watch_1x/{name}_1x.png", "cols": count, "rows": 1, "cell": [160, 160]},
        "grounded": grounded,
        "expected_baselines_2x": expected_baselines if expected_baselines is not None else ([303] * count if grounded else None),
    }


def has_raws(keys) -> bool:
    return all((RAW_DIR / f"stage3_hawk_{k}_raw.png").exists() for k in keys)


def main():
    os.makedirs(WATCH_DIR, exist_ok=True)
    os.makedirs(CANVAS_DIR, exist_ok=True)

    masters = {}
    for k in ("idle", "blink_half", "blink"):
        im = Image.open(RAW_DIR / f"stage3_hawk_{k}_raw.png").convert("RGBA")
        arr = np.asarray(im, dtype=np.float32) / 255.0
        arr[:, :, :3] *= arr[:, :, 3:4]
        masters[k] = arr

    rig = prepare_idle_rig()
    idle_frames = [render_idle_pose(masters, "idle", float(f), rig) for f in range(8)]
    blink_frames = [
        render_idle_pose(masters, "blink_half", 0.0, rig),
        render_idle_pose(masters, "blink", 0.0, rig),
    ]
    vfx_frames = [
        edge_fade(resize_premul(Image.open(RAW_DIR / f"stage3_hawk_vfx_gale_slash_{i}_raw.png"), (320, 320)), m=12)
        for i in range(4)
    ]

    layout = {
        "stage3_idle_8f": pack_sheet(idle_frames, "stage3_idle_8f", cols_2x=2, rows_2x=4, grounded=True),
        "stage3_blink_2f": pack_sheet(blink_frames, "stage3_blink_2f", cols_2x=2, rows_2x=1, grounded=True),
        "stage3_vfx_gale_slash_4f": pack_sheet(vfx_frames, "stage3_vfx_gale_slash_4f", cols_2x=2, rows_2x=2, grounded=False),
    }

    manifest_uses = {
        "idle": [f"stage3_idle_8f:f{i}" for i in range(8)],
        "blink_half": ["stage3_blink_2f:f0"],
        "blink": ["stage3_blink_2f:f1"],
    }

    # Optional full combat actions (automatically built once raw masters are ingested)
    attack_keys = ["crouch_attack", "attack_1", "attack_2", "attack_3", "attack_4", "attack_5"]
    if has_raws(attack_keys):
        # All 6 attack frames stay grounded or low-skim within foot_y=303 (±2px)
        atk_heights = [256, 272, 276, 274, 272, 274]
        atk_cxs = [150, 158, 166, 164, 156, 154]
        atk_bottoms = [304, 304, 302, 304, 304, 304]
        atk_frames = [
            place_in_cell(load_cropped_raw(k), atk_heights[i], atk_cxs[i], atk_bottoms[i])
            for i, k in enumerate(attack_keys)
        ]
        layout["stage3_attack_6f"] = pack_sheet(
            atk_frames, "stage3_attack_6f", cols_2x=2, rows_2x=3, grounded=True,
            expected_baselines=[b - 1 for b in atk_bottoms],
        )
        for i, k in enumerate(attack_keys):
            manifest_uses.setdefault(k, []).append(f"stage3_attack_6f:f{i}")

    guard_keys = ["crouch_attack", "guard_1", "guard_2", "guard_3"]
    if has_raws(guard_keys):
        grd_heights = [256, 274, 268, 274]
        grd_cxs = [152, 156, 148, 156]
        grd_frames = [
            place_in_cell(load_cropped_raw(k), grd_heights[i], grd_cxs[i], BASE)
            for i, k in enumerate(guard_keys)
        ]
        layout["stage3_guard_4f"] = pack_sheet(
            grd_frames, "stage3_guard_4f", cols_2x=2, rows_2x=2, grounded=True,
            expected_baselines=[303, 303, 303, 303],
        )
        for i, k in enumerate(guard_keys):
            manifest_uses.setdefault(k, []).append(f"stage3_guard_4f:f{i}")

    ult_keys = ["crouch_ultimate", "ultimate_1", "ultimate_2", "ultimate_3", "ultimate_4", "ultimate_5"]
    if has_raws(ult_keys):
        # Grounded crouch (303) -> airborne takeoff/apex/dive/slash (293..285) -> grounded landing (303)
        ult_heights = [254, 272, 272, 268, 268, 274]
        ult_cxs = [150, 156, 160, 164, 162, 154]
        ult_bottoms = [304, 294, 286, 288, 290, 304]
        ult_frames = [
            place_in_cell(load_cropped_raw(k), ult_heights[i], ult_cxs[i], ult_bottoms[i])
            for i, k in enumerate(ult_keys)
        ]
        layout["stage3_ultimate_6f"] = pack_sheet(
            ult_frames, "stage3_ultimate_6f", cols_2x=2, rows_2x=3, grounded=True,
            expected_baselines=[b - 1 for b in ult_bottoms],
        )
        for i, k in enumerate(ult_keys):
            manifest_uses.setdefault(k, []).append(f"stage3_ultimate_6f:f{i}")

    with open(OUT_DIR / "stage3_hawk_layout.json", "w") as f:
        json.dump(layout, f, indent=2)

    mpath = RAW_DIR / "stage3_hawk_manifest.json"
    if mpath.exists():
        manifest = json.load(open(mpath))
        for k, uses in manifest_uses.items():
            rk = f"stage3_hawk_{k}_raw"
            if rk in manifest:
                manifest[rk]["used_by"] = uses
        with open(mpath, "w") as f:
            json.dump(manifest, f, indent=2)


if __name__ == "__main__":
    main()
