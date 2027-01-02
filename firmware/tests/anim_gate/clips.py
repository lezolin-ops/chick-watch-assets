#!/usr/bin/python3
"""Motion gate for the baked CHIK v3 clips (stdlib only, decodes the shipped pack).

Checks the numeric rules of docs/design/animation-production-standard.md, section 4.2.
Exit code 1 when any rule fails.
"""
import argparse
import json
import struct
import sys
import zlib
from operator import ne
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CANVAS_W, CANVAS_H = 248, 279
MAX_FRAME_PX = 47432       # largest frame buffer already accepted on device
MARGIN_MIN = 3             # px between opaque pixels and the 248x279 canvas
SEAM_RATIO_MAX = 1.0       # seam step / largest step inside the clip
POP_RATIO_MAX = 4.0        # largest step / 90th-percentile step
GROUND_DRIFT_MAX = 2       # px, lowest opaque row across a grounded clip

# id, clip, segment, kind, grounded
#   loop: last frame continues into the first; once: starts and ends on the same rest pose;
#   link: connects two different poses on purpose
CLIPS = [
    ("idle_life", 0, None, "loop", True),
    ("happy", 1, None, "once", False),
    ("angry", 2, None, "once", False),
    ("sleep", 3, None, "loop", True),
    ("shy", 4, None, "once", True),
    ("sad", 5, None, "once", True),
    ("surprise", 6, None, "once", False),
    ("proud", 7, None, "once", True),
    ("walk_right", 8, None, "loop", False),
    ("sit_down", 9, 0, "link", False),
    ("sit_loop", 9, 1, "loop", True),
    ("sit_up", 9, 2, "link", False),
    ("peck", 11, 0, "once", True),
    ("look", 11, 1, "once", True),
    ("scratch", 11, 2, "once", False),
    ("preen", 11, 3, "once", True),
    ("doze", 11, 4, "once", True),
    ("flutter", 11, 5, "once", False),
    ("turn", 11, 6, "link", False),
    ("profile_rest", 11, 7, "loop", True),
    ("shelter", 11, 8, "link", False),
    ("shelter_blink", 11, 9, "once", True),
]


def parse(pack):
    magic, version, count = struct.unpack_from("<4sHH", pack)
    if magic != b"CHIK" or version != 3:
        raise SystemExit(f"not a CHIK v3 pack: {magic!r} v{version}")
    clips = []
    for i in range(count):
        (_, _, _, _, crop_x, crop_y, w, h, n, frame_ms, pal_n, seg_n,
         pal_off, tbl_off, seg_off, _) = struct.unpack_from("<12H4I", pack, 24 + i * 40)
        clips.append({
            "x": crop_x, "y": crop_y, "w": w, "h": h, "n": n, "ms": frame_ms,
            "visible": [pack[pal_off + k * 3 + 2] > 16 for k in range(pal_n)],
            "segs": [struct.unpack_from("<HH", pack, seg_off + s * 8) for s in range(seg_n)],
            "frames": [struct.unpack_from("<IIHH", pack, tbl_off + f * 12) for f in range(n)],
        })
    return clips


def apply_delta_rle(blob, dst):
    i = pos = 0
    while i < len(blob):
        ctrl = blob[i]
        i += 1
        if ctrl < 0x7F:
            pos += ctrl + 1
        elif ctrl == 0x7F:
            pos += blob[i] | blob[i + 1] << 8
            i += 2
        elif ctrl < 0xC0:
            run = (ctrl & 0x3F) + 2
            dst[pos:pos + run] = blob[i:i + 1] * run
            i += 1
            pos += run
        else:
            run = (ctrl & 0x3F) + 1
            dst[pos:pos + run] = blob[i:i + run]
            i += run
            pos += run


def decode(pack, clip, seg):
    start, count = clip["segs"][seg] if seg is not None else (0, clip["n"])
    key = start
    while key and not clip["frames"][key][3] & 1:
        key -= 1
    buf = bytearray(clip["w"] * clip["h"])
    for f in range(key, start + count):
        off, size, _, flags = clip["frames"][f]
        data = pack[off:off + size]
        apply_delta_rle(zlib.decompress(data, -15) if flags & 2 else data, buf)
        if f >= start:
            yield bytes(buf)


def measure(pack, clip, seg):
    w, h = clip["w"], clip["h"]
    table = bytes(int(k < len(clip["visible"]) and clip["visible"][k]) for k in range(256))
    first = prev = None
    steps, feet = [], []
    left, top, right, bottom = w, h, -1, -1
    for frame in decode(pack, clip, seg):
        mask = frame.translate(table)
        rows = [mask[y * w:(y + 1) * w] for y in range(h)]
        used = [y for y, row in enumerate(rows) if 1 in row]
        top, bottom = min(top, used[0]), max(bottom, used[-1])
        for y in used:
            left = min(left, rows[y].index(1))
            right = max(right, rows[y].rindex(1))
        feet.append(used[-1] + clip["y"])
        if prev is not None:
            steps.append(sum(map(ne, prev, frame)))
        first = first or frame
        prev = frame
    ordered = sorted(steps)
    return {
        "frames": len(feet),
        "margin": min(left + clip["x"], top + clip["y"],
                      CANVAS_W - 1 - right - clip["x"], CANVAS_H - 1 - bottom - clip["y"]),
        "seam": sum(map(ne, first, prev)),
        "max_step": ordered[-1],
        "p90_step": ordered[int(len(ordered) * 0.9)],
        "ground_drift": max(feet) - min(feet),
        "frame_px": w * h,
    }


def judge(m, kind, grounded):
    bad = []
    if m["margin"] < MARGIN_MIN:
        bad.append(f"削边：留白 {m['margin']}px < {MARGIN_MIN}px")
    if m["frame_px"] > MAX_FRAME_PX:
        bad.append(f"单帧 {m['frame_px']}px 超过已验收缓冲 {MAX_FRAME_PX}px")
    if kind != "link" and m["seam"] > m["max_step"] * SEAM_RATIO_MAX:
        bad.append(f"接缝跳变：首尾差 {m['seam']}px > 段内最大步长 {m['max_step']}px")
    if m["p90_step"] and m["max_step"] > m["p90_step"] * POP_RATIO_MAX:
        bad.append(f"段内跳帧：最大步长 {m['max_step']}px > {POP_RATIO_MAX:g} 倍 P90（{m['p90_step']}px）")
    if grounded and m["ground_drift"] > GROUND_DRIFT_MAX:
        bad.append(f"脚底漂移 {m['ground_drift']}px > {GROUND_DRIFT_MAX}px")
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--pack", type=Path, default=ROOT / "firmware/assets_vec/chick_alpha_assets.bin")
    ap.add_argument("--json", type=Path)
    args = ap.parse_args()
    pack = args.pack.read_bytes()
    clips = parse(pack)
    rows, failed = [], 0
    for name, index, seg, kind, grounded in CLIPS:
        m = measure(pack, clips[index], seg)
        bad = judge(m, kind, grounded)
        failed += bool(bad)
        rows.append({"id": name, "kind": kind, **m, "fail": bad})
        print(f"  [{'FAIL' if bad else 'PASS'}] {name:<14s} {kind:<4s} margin={m['margin']:<3d}"
              f"seam={m['seam']:<6d}max_step={m['max_step']:<6d}p90={m['p90_step']:<6d}"
              f"ground={m['ground_drift']:<3d}{'  ' + '；'.join(bad) if bad else ''}")
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(rows, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"Clip gate: {len(rows) - failed} PASS, {failed} FAIL")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
