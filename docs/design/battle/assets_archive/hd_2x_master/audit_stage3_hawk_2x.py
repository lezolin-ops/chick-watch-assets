#!/usr/bin/env python3
"""
Hard-gate automated audit & preview generator for Stage 3 Battle Hawk (青岚战鹰).
Audits all entries in stage3_hawk_layout.json and outputs per-action 2x #000000 inspection grids + GIFs
into docs/design/battle/stage3_preview/.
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

ACTION_META = {
    "stage3_idle_8f": {
        "labels": ["f0 rest", "f1 inhale+", "f2 inhale++", "f3 apex", "f4 linger", "f5 exhale", "f6 settle", "f7 recover"],
        "gif_ms": 90,
        "blank_tail": 0,
    },
    "stage3_attack_6f": {
        "labels": ["f0 crouch", "f1 launch", "f2 peak slash", "f3 follow", "f4 brake", "f5 recover"],
        "gif_ms": 90,
        "blank_tail": 0,
    },
    "stage3_guard_4f": {
        "labels": ["f0 brace", "f1 feather shield", "f2 impact recoil", "f3 counter open"],
        "gif_ms": 110,
        "blank_tail": 0,
    },
    "stage3_ultimate_6f": {
        "labels": ["f0 charge", "f1 takeoff", "f2 apex wings", "f3 dive", "f4 sky-split!", "f5 land"],
        "gif_ms": 95,
        "blank_tail": 0,
    },
    "stage3_vfx_gale_slash_4f": {
        "labels": ["f0 ignite", "f1 peak slash", "f2 gale burst", "f3 dissipate"],
        "gif_ms": 80,
        "blank_tail": 3,
    },
}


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


def render_grid_and_gif(name: str, frames, stats, is_vfx: bool, title_note: str, frame_labels, gif_ms: int, blank_tail: int = 0):
    font_title = load_font(20)
    font_lbl = load_font(15)
    font_sm = load_font(13)

    count = len(frames)
    cols = min(4, count) if count != 6 else 3
    rows = (count + cols - 1) // cols
    cw, ch = 320, 320
    pad_x, pad_y = 14, 14
    hdr_h = 56
    cell_hdr = 24
    cell_ftr = 26
    tile_w = cw + pad_x
    tile_h = cell_hdr + ch + cell_ftr + pad_y
    W = max(720, pad_x + cols * tile_w)
    H = hdr_h + rows * tile_h + 8

    grid_img = Image.new("RGBA", (W, H), (0, 0, 0, 255))
    draw = ImageDraw.Draw(grid_img)
    draw.text((16, 14), title_note, font=font_title, fill=(245, 245, 245, 255))

    com_xs = [s["com_x"] for s in stats]
    mean_com_x = sum(com_xs) / len(com_xs)

    for i, cell_arr in enumerate(frames):
        col = i % cols
        row = i // cols
        x = pad_x + col * tile_w
        y = hdr_h + row * tile_h
        st = stats[i]
        lbl = frame_labels[i] if i < len(frame_labels) else f"f{i}"
        draw.text((x + 4, y + 3), f"{lbl}  (idx {i})", font=font_lbl, fill=(255, 224, 130, 255))
        cy = y + cell_hdr
        draw.rectangle((x, cy, x + cw - 1, cy + ch - 1), fill=(0, 0, 0, 255), outline=(65, 65, 72, 255))

        if not is_vfx:
            cx_ref = int(round(x + mean_com_x))
            draw.line((cx_ref, cy + 1, cx_ref, cy + 14), fill=(70, 195, 255, 255), width=1)
            draw.line((cx_ref, cy + ch - 14, cx_ref, cy + ch - 2), fill=(70, 195, 255, 255), width=1)

        grid_img.alpha_composite(Image.fromarray(cell_arr, "RGBA"), (x, cy))
        draw = ImageDraw.Draw(grid_img)

        if not is_vfx:
            by = cy + 304
            draw.line((x + 1, by, x + cw - 2, by), fill=(255, 48, 48, 255), width=2)
            draw.line((x + 1, cy + 303, x + 28, cy + 303), fill=(255, 110, 110, 255), width=1)
            draw.line((x + cw - 29, cy + 303, x + cw - 2, cy + 303), fill=(255, 110, 110, 255), width=1)
            ftr = f"foot_y={st['baseline']} | CoM_x={st['com_x']:.1f} | m={st['min_margin_alpha12']} | halo={st['white_halo']}"
        else:
            for cx, cy_off, dx, dy in [(160, 24, 0, 12), (160, 284, 0, 12), (24, 160, 12, 0), (284, 160, 12, 0)]:
                draw.line((x + cx, cy + cy_off, x + cx + dx, cy + cy_off + dy), fill=(70, 195, 255, 255), width=1)
            ftr = f"VFX 320x320 | m={st['min_margin_alpha12']} | halo={st['white_halo']} | nz={st['transparent_rgb_nonzero']}"

        draw.text((x + 4, cy + ch + 5), ftr, font=font_sm, fill=(210, 215, 220, 255))

    grid_path = PREVIEW_DIR / f"{name}_grid_2x.png"
    grid_img.convert("RGB").save(grid_path, optimize=True)

    gif_frames = []
    for i, cell_arr in enumerate(frames):
        bg = Image.new("RGBA", (320, 320), (0, 0, 0, 255))
        bg.alpha_composite(Image.fromarray(cell_arr, "RGBA"), (0, 0))
        d = ImageDraw.Draw(bg)
        if not is_vfx:
            d.line((6, 304, 34, 304), fill=(180, 45, 45, 255), width=1)
            d.line((286, 304, 314, 304), fill=(180, 45, 45, 255), width=1)
        d.text((10, 8), f"f{i}", font=font_sm, fill=(140, 145, 155, 255))
        gif_frames.append(bg.convert("RGB").quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE))

    for _ in range(blank_tail):
        blank = Image.new("RGB", (320, 320), (0, 0, 0))
        gif_frames.append(blank.quantize(colors=16, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE))

    gif_path = PREVIEW_DIR / f"{name}_preview_2x.gif"
    gif_frames[0].save(
        gif_path,
        save_all=True,
        append_images=gif_frames[1:],
        duration=gif_ms,
        loop=0,
        disposal=2,
        optimize=False,
    )
    return grid_path, gif_path


def main():
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    layout = json.load(open(OUT_DIR / "stage3_hawk_layout.json"))

    report = {}
    errors = []

    for name, spec in layout.items():
        is_vfx = "_vfx_" in name
        grounded = bool(spec.get("grounded", not is_vfx))
        expected_b2 = spec.get("expected_baselines_2x")
        count = spec["horizontal_2x"]["cols"]

        strip_2x = Image.open(OUT_DIR / spec["horizontal_2x"]["path"]).convert("RGBA")
        grid_2x = Image.open(OUT_DIR / spec["canvas_grid_2x"]["path"]).convert("RGBA")
        canvas_im = Image.open(CANVAS_DIR / f"{name}.png").convert("RGBA")
        watch_im = Image.open(OUT_DIR / spec["watch_1x"]["path"]).convert("RGBA")

        assert strip_2x.size == (320 * count, 320), (name, strip_2x.size)
        assert watch_im.size == (160 * count, 160), (name, watch_im.size)
        assert np.array_equal(np.array(grid_2x), np.array(canvas_im)), (name, "canvas mismatch")

        cols_g = spec["canvas_grid_2x"]["cols"]
        frames = []
        stats = []
        watch_baselines = []

        for i in range(count):
            cell = np.array(strip_2x.crop((i * 320, 0, (i + 1) * 320, 320)))
            gx = (i % cols_g) * 320
            gy = (i // cols_g) * 320
            gcell = np.array(grid_2x.crop((gx, gy, gx + 320, gy + 320)))
            assert np.array_equal(cell, gcell), f"{name}:f{i} strip/grid mismatch"

            a = cell[:, :, 3]
            rgb = cell[:, :, :3].astype(np.int32)
            vis = a > 12
            ys, xs = np.where(vis)
            l, r, t, b = int(xs.min()), int(319 - xs.max()), int(ys.min()), int(ys.max())
            ay, ax = np.where(a > 0)
            min_any = int(min(ax.min(), 319 - ax.max(), ay.min(), 319 - ay.max()))
            border = int(max(a[0].max(), a[-1].max(), a[:, 0].max(), a[:, -1].max()))

            w_a = a.astype(np.float64)
            yy_g, xx_g = np.mgrid[:320, :320]
            com_x = float((xx_g * w_a).sum() / max(float(w_a.sum()), 1.0))
            com_y = float((yy_g * w_a).sum() / max(float(w_a.sum()), 1.0))

            neutral = (a > 0) & (a < 245) & (rgb.min(2) > 175) & ((rgb.max(2) - rgb.min(2)) < 35)
            trans_u8 = Image.fromarray(np.uint8(a == 0) * 255)
            near_trans = np.asarray(trans_u8.filter(ImageFilter.MaxFilter(7))) > 0
            halo = int((neutral & near_trans).sum()) if not is_vfx else 0

            interior = np.asarray(Image.fromarray(np.uint8(a > 32) * 255).filter(ImageFilter.MinFilter(7))) > 0
            holes = int((interior & (a < 210)).sum()) if not is_vfx else 0
            comps = count_components(a > 32)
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
                "min_margin_alpha12": min(l, r, t, int(319 - b)),
                "min_margin_any_alpha": min_any,
                "border_alpha": border,
                "white_halo": halo,
                "translucent_interior": holes,
                "components": len(comps),
                "transparent_rgb_nonzero": nz_trans,
            }

            if st["min_margin_alpha12"] < 12:
                errors.append([name, i, "margin", st["min_margin_alpha12"]])
            if border:
                errors.append([name, i, "border", border])
            if grounded and expected_b2 is not None:
                exp = expected_b2[i]
                if abs(b - exp) > 2:
                    errors.append([name, i, "baseline_2x", b, exp])
                if exp == 303 and abs(wb - 151) > 1:
                    errors.append([name, i, "baseline_1x", wb, 151])
            if not is_vfx and (halo > 0 or int(neutral.sum()) > 0):
                errors.append([name, i, "white_halo", halo, int(neutral.sum())])
            if holes > 0:
                errors.append([name, i, "translucent_interior", holes])
            if not is_vfx and len(comps) != 1:
                errors.append([name, i, "components", len(comps)])
            if nz_trans > 0:
                errors.append([name, i, "transparent_rgb", nz_trans])

            frames.append(cell)
            stats.append(st)

        adj = []
        for i in range(count):
            a0 = frames[i].astype(np.float32) / 255.0
            a1 = frames[(i + 1) % count].astype(np.float32) / 255.0
            adj.append(round(float(np.abs(a1 - a0).mean()), 5))

        if name == "stage3_idle_8f":
            wrap_diff = adj[7]
            if wrap_diff > max(adj[:7]) * 1.15:
                errors.append([name, "loop_wrap", wrap_diff, max(adj[:7])])

        baselines = [s["baseline"] for s in stats]
        com_xs = [s["com_x"] for s in stats]
        spread_y = max(baselines) - min(baselines)
        spread_x = round(max(com_xs) - min(com_xs), 2)

        report[name] = {
            "size_2x_horizontal": list(strip_2x.size),
            "size_2x_canvas_grid": list(grid_2x.size),
            "size_1x": list(watch_im.size),
            "baseline_2x": baselines,
            "baseline_2x_spread_px": spread_y,
            "baseline_1x": watch_baselines,
            "com_x_spread_px": spread_x,
            "min_margin_alpha12": min(s["min_margin_alpha12"] for s in stats),
            "white_halo_total": sum(s["white_halo"] for s in stats),
            "translucent_interior_total": sum(s["translucent_interior"] for s in stats),
            "transparent_rgb_nonzero_total": sum(s["transparent_rgb_nonzero"] for s in stats),
            "adj_frame_mae": adj,
            "frames": stats,
        }

        if name in ACTION_META:
            meta = ACTION_META[name]
            note = (
                f"Stage 3 青岚战鹰 {name} — 2x (320x320/frame) on #000000 | Red: y=303 | halo=0"
                if not is_vfx
                else f"Stage 3 青岚战鹰 {name} — 2x (320x320/frame) on #000000 | cyan-gold wind-thunder slash | halo=0"
            )
            render_grid_and_gif(
                name, frames, stats, is_vfx=is_vfx, title_note=note,
                frame_labels=meta["labels"], gif_ms=meta["gif_ms"], blank_tail=meta["blank_tail"],
            )

        print(f"[{name}] 2x={strip_2x.size}, 1x={watch_im.size}, baseline={baselines}, com_x_spread={spread_x}, margin={report[name]['min_margin_alpha12']}, halo={report[name]['white_halo_total']}, holes={report[name]['translucent_interior_total']}, nz={report[name]['transparent_rgb_nonzero_total']}")

    with open(OUT_DIR / "stage3_hawk_2x_audit.json", "w") as f:
        json.dump({"sheets": report, "errors": errors}, f, indent=2)

    print("errors:", errors)
    assert not errors, f"HARD GATE FAILED: {errors}"


if __name__ == "__main__":
    main()
