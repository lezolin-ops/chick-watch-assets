#!/usr/bin/env python3
"""
Hard-gate automated audit & acceptance deliverable generator for Stage 3 Battle Hawk (青岚战鹰).
Verifies:
  - hd_2x_master/stage3_idle_8f.png (2560x320 horizontal 2x strip)
  - hd_2x_master/stage3_idle_8f_2x.png & docs/battle_canvas_assets/stage3_idle_8f.png (640x1280 2x4 Canvas grid)
  - hd_2x_master/watch_1x/stage3_idle_8f_1x.png (1280x160 horizontal 1x watch strip)
Generates:
  - docs/design/battle/assets_archive/hd_2x_master/stage3_hawk_2x_audit.json
  - docs/design/battle/stage3_preview/stage3_idle_8f_grid_2x.png (2x #000000 frame grid + red baseline)
  - docs/design/battle/stage3_preview/stage3_idle_8f_preview_2x.gif (2x #000000 11fps animated GIF)
"""
import json
import os
from collections import deque
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

OUT_DIR = Path(__file__).resolve().parent
BATTLE_DIR = OUT_DIR.parents[1]
PREVIEW_DIR = BATTLE_DIR / "stage3_preview"
REPO_ROOT = OUT_DIR.parents[4]
CANVAS_DIR = REPO_ROOT / "docs" / "battle_canvas_assets"


def count_components(mask: np.ndarray):
    h, w = mask.shape
    vis = np.zeros_like(mask, dtype=bool)
    comps = []
    ys, xs = np.where(mask)
    for y0, x0 in zip(ys.tolist(), xs.tolist()):
        if vis[y0, x0]:
            continue
        q = deque([(y0, x0)])
        vis[y0, x0] = True
        sz = 0
        while q:
            y, x = q.popleft()
            sz += 1
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    if dy == 0 and dx == 0:
                        continue
                    ny, nx = y + dy, x + dx
                    if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not vis[ny, nx]:
                        vis[ny, nx] = True
                        q.append((ny, nx))
        comps.append(sz)
    comps.sort(reverse=True)
    return comps


def load_font(size: int):
    for p in (
        "/System/Library/Fonts/STHeiti Medium.ttc",
        "/System/Library/Fonts/Hiragino Sans GB.ttc",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Helvetica.ttc",
    ):
        if os.path.exists(p):
            try:
                return ImageFont.truetype(p, size)
            except Exception:
                pass
    return ImageFont.load_default()


def main():
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    layout = json.load(open(OUT_DIR / "stage3_hawk_layout.json"))["stage3_idle_8f"]

    strip_2x = Image.open(OUT_DIR / layout["horizontal_2x"]["path"]).convert("RGBA")
    grid_2x = Image.open(OUT_DIR / layout["canvas_grid_2x"]["path"]).convert("RGBA")
    canvas_im = Image.open(CANVAS_DIR / "stage3_idle_8f.png").convert("RGBA")
    watch_im = Image.open(OUT_DIR / layout["watch_1x"]["path"]).convert("RGBA")

    assert strip_2x.size == (2560, 320), strip_2x.size
    assert grid_2x.size == (640, 1280), grid_2x.size
    assert canvas_im.size == (640, 1280), canvas_im.size
    assert watch_im.size == (1280, 160), watch_im.size
    assert np.array_equal(np.array(grid_2x), np.array(canvas_im)), "2x grid and canvas asset mismatch"

    errors = []
    frames = []
    stats = []
    watch_baselines = []

    for i in range(8):
        cell = np.array(strip_2x.crop((i * 320, 0, (i + 1) * 320, 320)))
        gx = (i % 2) * 320
        gy = (i // 2) * 320
        gcell = np.array(grid_2x.crop((gx, gy, gx + 320, gy + 320)))
        assert np.array_equal(cell, gcell), f"Frame {i} mismatch between horizontal strip and 2x4 grid"

        a = cell[:, :, 3]
        rgb = cell[:, :, :3].astype(np.int32)
        vis = a > 12
        ys, xs = np.where(vis)
        l = int(xs.min())
        r = int(319 - xs.max())
        t = int(ys.min())
        b = int(ys.max())
        ay, ax = np.where(a > 0)
        min_any = int(min(ax.min(), 319 - ax.max(), ay.min(), 319 - ay.max()))
        border = int(max(a[0].max(), a[-1].max(), a[:, 0].max(), a[:, -1].max()))

        w_a = a.astype(np.float64)
        total_w = float(w_a.sum())
        yy_g, xx_g = np.mgrid[:320, :320]
        com_x = float((xx_g * w_a).sum() / total_w)
        com_y = float((yy_g * w_a).sum() / total_w)

        neutral = (a > 0) & (a < 245) & (rgb.min(2) > 175) & ((rgb.max(2) - rgb.min(2)) < 35)
        trans_u8 = Image.fromarray(np.uint8(a == 0) * 255)
        near_trans = np.asarray(trans_u8.filter(ImageFilter.MaxFilter(7))) > 0
        halo = int((neutral & near_trans).sum())

        interior = np.asarray(Image.fromarray(np.uint8(a > 32) * 255).filter(ImageFilter.MinFilter(7))) > 0
        holes = int((interior & (a < 210)).sum())

        comps = count_components(a > 32)
        tiny = sum(1 for c in comps[1:] if c < 8)
        nz_trans = int(((a == 0) & (rgb.max(2) > 0)).sum())

        wc = np.array(watch_im.crop((i * 160, 0, (i + 1) * 160, 160)))
        wys, _ = np.where(wc[:, :, 3] > 12)
        wb = int(wys.max())
        watch_baselines.append(wb)

        st = {
            "frame": i,
            "left": l,
            "right": r,
            "top": t,
            "bottom_margin": int(319 - b),
            "baseline": b,
            "watch_1x_baseline": wb,
            "com_x": round(com_x, 2),
            "com_y": round(com_y, 2),
            "area_px": int(vis.sum()),
            "min_margin_alpha12": min(l, r, t, int(319 - b)),
            "min_margin_any_alpha": min_any,
            "border_alpha": border,
            "white_halo": halo,
            "character_white_semitransparent": int(neutral.sum()),
            "translucent_interior": holes,
            "components": len(comps),
            "tiny_components": tiny,
            "transparent_rgb_nonzero": nz_trans,
        }

        if st["min_margin_alpha12"] < 12:
            errors.append(["stage3_idle_8f", i, "margin", st["min_margin_alpha12"]])
        if border:
            errors.append(["stage3_idle_8f", i, "border", border])
        if abs(b - 303) > 2:
            errors.append(["stage3_idle_8f", i, "baseline_2x", b, 303])
        if abs(wb - 151) > 1:
            errors.append(["stage3_idle_8f", i, "baseline_1x", wb, 151])
        if halo > 0 or int(neutral.sum()) > 0:
            errors.append(["stage3_idle_8f", i, "white_halo", halo, int(neutral.sum())])
        if holes > 0:
            errors.append(["stage3_idle_8f", i, "translucent_interior", holes])
        if len(comps) != 1:
            errors.append(["stage3_idle_8f", i, "components", len(comps)])
        if nz_trans > 0:
            errors.append(["stage3_idle_8f", i, "transparent_rgb", nz_trans])

        frames.append(cell)
        stats.append(st)

    adj_diffs = []
    for i in range(8):
        a0 = frames[i].astype(np.float32) / 255.0
        a1 = frames[(i + 1) % 8].astype(np.float32) / 255.0
        adj_diffs.append(round(float(np.abs(a1 - a0).mean()), 5))
    wrap_diff = adj_diffs[7]
    max_inner = max(adj_diffs[:7])
    if wrap_diff > max_inner * 1.15:
        errors.append(["stage3_idle_8f", "loop_wrap", wrap_diff, max_inner])

    com_xs = [s["com_x"] for s in stats]
    com_x_spread = round(max(com_xs) - min(com_xs), 2)
    baselines = [s["baseline"] for s in stats]
    baseline_spread = max(baselines) - min(baselines)

    report = {
        "stage3_idle_8f": {
            "size_2x_horizontal": list(strip_2x.size),
            "size_2x_canvas_grid": list(grid_2x.size),
            "size_1x": list(watch_im.size),
            "baseline_2x": baselines,
            "baseline_2x_spread_px": baseline_spread,
            "baseline_1x": watch_baselines,
            "com_x_spread_px": com_x_spread,
            "min_margin_alpha12": min(s["min_margin_alpha12"] for s in stats),
            "min_margin_any_alpha": min(s["min_margin_any_alpha"] for s in stats),
            "white_halo_total": sum(s["white_halo"] for s in stats),
            "translucent_interior_total": sum(s["translucent_interior"] for s in stats),
            "transparent_rgb_nonzero_total": sum(s["transparent_rgb_nonzero"] for s in stats),
            "adj_frame_mae": adj_diffs,
            "wrap_f7_to_f0_mae": wrap_diff,
            "frames": stats,
        },
        "errors": errors,
    }
    with open(OUT_DIR / "stage3_hawk_2x_audit.json", "w") as f:
        json.dump(report, f, indent=2)

    # Deliverable: 2x pure #000000 black background frame-by-frame inspection grid
    font_title = load_font(20)
    font_lbl = load_font(15)
    font_sm = load_font(13)

    cols, rows = 4, 2
    cw, ch = 320, 320
    pad_x, pad_y = 14, 14
    hdr_h = 56
    cell_hdr = 24
    cell_ftr = 26
    tile_w = cw + pad_x
    tile_h = cell_hdr + ch + cell_ftr + pad_y
    W = pad_x + cols * tile_w
    H = hdr_h + rows * tile_h + 8

    grid_img = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    draw = ImageDraw.Draw(grid_img)
    draw.text(
        (16, 14),
        f"Stage 3 青岚战鹰 stage3_idle_8f — 2x (320x320/frame) on #000000 | Red: foot_y=303 | spread={baseline_spread}px | CoM_x spread={com_x_spread}px | halo=0",
        font=font_title,
        fill=(245, 245, 245, 255),
    )

    mean_com_x = sum(com_xs) / len(com_xs)
    frame_notes = [
        "f0 rest",
        "f1 inhale+",
        "f2 inhale++",
        "f3 apex",
        "f4 linger",
        "f5 half-blink",
        "f6 blink",
        "f7 recover",
    ]
    for i, cell_arr in enumerate(frames):
        col = i % cols
        row = i // cols
        x = pad_x + col * tile_w
        y = hdr_h + row * tile_h
        st = stats[i]

        draw.text((x + 4, y + 3), f"{frame_notes[i]}  (strip idx {i})", font=font_lbl, fill=(255, 224, 130, 255))
        cy = y + cell_hdr
        draw.rectangle((x, cy, x + cw - 1, cy + ch - 1), fill=(0, 0, 0, 255), outline=(65, 65, 72, 255))
        cx_ref = int(round(x + mean_com_x))
        draw.line((cx_ref, cy + 1, cx_ref, cy + 14), fill=(70, 195, 255, 255), width=1)
        draw.line((cx_ref, cy + ch - 14, cx_ref, cy + ch - 2), fill=(70, 195, 255, 255), width=1)

        grid_img.alpha_composite(Image.fromarray(cell_arr, "RGBA"), (x, cy))
        draw = ImageDraw.Draw(grid_img)

        by = cy + 304
        draw.line((x + 1, by, x + cw - 2, by), fill=(255, 48, 48, 255), width=2)
        draw.line((x + 1, cy + 303, x + 28, cy + 303), fill=(255, 110, 110, 255), width=1)
        draw.line((x + cw - 29, cy + 303, x + cw - 2, cy + 303), fill=(255, 110, 110, 255), width=1)

        draw.text(
            (x + 4, cy + ch + 5),
            f"foot_y={st['baseline']} | CoM_x={st['com_x']:.1f} | m={st['min_margin_alpha12']} | halo={st['white_halo']}",
            font=font_sm,
            fill=(210, 215, 220, 255),
        )

    grid_preview_path = PREVIEW_DIR / "stage3_idle_8f_grid_2x.png"
    grid_img.convert("RGB").save(grid_preview_path, optimize=True)

    # Deliverable: 2x pure #000000 black background dynamic preview GIF (11fps)
    gif_frames = []
    for i, cell_arr in enumerate(frames):
        bg = Image.new("RGBA", (320, 320), (0, 0, 0, 255))
        bg.alpha_composite(Image.fromarray(cell_arr, "RGBA"), (0, 0))
        d = ImageDraw.Draw(bg)
        d.line((6, 304, 34, 304), fill=(180, 45, 45, 255), width=1)
        d.line((286, 304, 314, 304), fill=(180, 45, 45, 255), width=1)
        d.text((10, 8), f"f{i}", font=font_sm, fill=(140, 145, 155, 255))
        gif_frames.append(bg.convert("RGB").quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE))

    gif_preview_path = PREVIEW_DIR / "stage3_idle_8f_preview_2x.gif"
    gif_frames[0].save(
        gif_preview_path,
        save_all=True,
        append_images=gif_frames[1:],
        duration=90,
        loop=0,
        disposal=2,
        optimize=False,
    )

    print("=== STAGE 3 IDLE 8F AUDIT SUMMARY ===")
    s = report["stage3_idle_8f"]
    print(f"horizontal_2x={s['size_2x_horizontal']}, canvas_grid_2x={s['size_2x_canvas_grid']}, watch_1x={s['size_1x']}")
    print(f"baseline_2x={s['baseline_2x']} (spread={s['baseline_2x_spread_px']}px), baseline_1x={s['baseline_1x']}")
    print(f"com_x_spread={s['com_x_spread_px']}px, min_margin={s['min_margin_alpha12']}, halo={s['white_halo_total']}, holes={s['translucent_interior_total']}, nz_trans={s['transparent_rgb_nonzero_total']}")
    print(f"wrap_f7_to_f0={s['wrap_f7_to_f0_mae']}, errors={errors}")
    print(f"Saved grid: {grid_preview_path}")
    print(f"Saved gif:  {gif_preview_path}")
    assert not errors, f"HARD GATE FAILED: {errors}"


if __name__ == "__main__":
    main()
