#!/usr/bin/env python3
"""Pack watch_1x battle PNGs into firmware/assets_vec/battle_stage1.bin (BTL1).

Deterministic, stdlib-only. Sprites use a 256-color RGB565 palette + A8 so
runtime PSRAM stays inside the 8 MB budget. Backgrounds stay RGB565.
"""
from __future__ import annotations

import hashlib
import os
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "docs/design/battle/assets_archive/hd_2x_master/watch_1x"
OUT = ROOT / "firmware/assets_vec/battle_stage1.bin"

# id, filename, frames, kind: bg / sprite
SHEETS = [
    (0, "bg_forest_base.png", 1, "bg"),
    (1, "bg_forest_sunbeams.png", 1, "overlay"),
    (2, "stage1_idle_8f.png", 8, "sprite"),
    (3, "stage1_guard_4f.png", 4, "sprite"),
    (4, "stage1_attack_6f.png", 6, "sprite"),
    (5, "stage1_hurt_4f.png", 4, "sprite"),
    (6, "stage2_idle_8f.png", 8, "sprite"),
    (7, "stage2_guard_4f.png", 4, "sprite"),
    (8, "stage2_attack_6f.png", 6, "sprite"),
    (9, "stage2_ultimate_6f.png", 6, "sprite"),
    (10, "beetle_idle_6f.png", 6, "sprite"),
    (11, "beetle_windup_6f.png", 6, "sprite"),
    (12, "beetle_attack_6f.png", 6, "sprite"),
    (13, "beetle_hurt_stagger_6f.png", 6, "sprite"),
    (14, "beetle_roll_ball_4f.png", 4, "sprite"),
    (15, "stage2_vfx_cyan_slash_4f.png", 4, "sprite"),
    (16, "stage2_vfx_parry_ring_4f.png", 4, "sprite"),
]


def raw_deflate(data: bytes) -> bytes:
    co = zlib.compressobj(level=9, method=zlib.DEFLATED, wbits=-15)
    return co.compress(data) + co.flush()


def raw_inflate(data: bytes) -> bytes:
    return zlib.decompress(data, -15)


def paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def decode_png(path: Path) -> tuple[int, int, bytes]:
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"not a PNG: {path}")
    pos = 8
    w = h = bit = color = interlace = 0
    idat = bytearray()
    while pos + 8 <= len(data):
        ln = struct.unpack(">I", data[pos : pos + 4])[0]
        tag = data[pos + 4 : pos + 8]
        chunk = data[pos + 8 : pos + 8 + ln]
        pos += 12 + ln
        if tag == b"IHDR":
            w, h, bit, color, _comp, _filt, interlace = struct.unpack(">IIBBBBB", chunk)
        elif tag == b"IDAT":
            idat.extend(chunk)
        elif tag == b"IEND":
            break
    if bit != 8 or color != 6 or interlace != 0:
        raise ValueError(f"expected 8-bit RGBA non-interlaced: {path}")
    raw = zlib.decompress(bytes(idat))
    bpp = 4
    stride = w * bpp
    rows = []
    prev = bytearray(stride)
    i = 0
    for _y in range(h):
        filt = raw[i]
        i += 1
        row = bytearray(raw[i : i + stride])
        i += stride
        if filt == 1:
            for x in range(stride):
                left = row[x - bpp] if x >= bpp else 0
                row[x] = (row[x] + left) & 255
        elif filt == 2:
            for x in range(stride):
                row[x] = (row[x] + prev[x]) & 255
        elif filt == 3:
            for x in range(stride):
                left = row[x - bpp] if x >= bpp else 0
                row[x] = (row[x] + ((left + prev[x]) >> 1)) & 255
        elif filt == 4:
            for x in range(stride):
                left = row[x - bpp] if x >= bpp else 0
                up = prev[x]
                ul = prev[x - bpp] if x >= bpp else 0
                row[x] = (row[x] + paeth(left, up, ul)) & 255
        elif filt != 0:
            raise ValueError(f"bad PNG filter {filt} in {path}")
        rows.append(bytes(row))
        prev = row
    return w, h, b"".join(rows)


def rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def clean_rgba(rgba: bytes) -> bytes:
    """Kill near-transparent fringe and white halos on dark forest scenes."""
    out = bytearray(rgba)
    for i in range(0, len(out), 4):
        r, g, b, a = out[i], out[i + 1], out[i + 2], out[i + 3]
        if a < 10:
            out[i : i + 4] = b"\x00\x00\x00\x00"
            continue
        if a < 220 and r > 210 and g > 210 and b > 210:
            a = (a * 2) // 5
            if a < 10:
                out[i : i + 4] = b"\x00\x00\x00\x00"
                continue
            out[i + 3] = a
        # Zero RGB when fully keyed so later RGB565 never stores white in holes.
        if out[i + 3] == 0:
            out[i] = out[i + 1] = out[i + 2] = 0
    return bytes(out)


def median_cut(colors: list[tuple[int, int, int]], limit: int) -> list[tuple[int, int, int]]:
    if not colors:
        return [(0, 0, 0)]
    buckets = [colors]
    while len(buckets) < limit:
        buckets.sort(key=lambda b: max(max(c[k] for c in b) - min(c[k] for c in b) for k in range(3)) * len(b), reverse=True)
        bucket = buckets.pop(0)
        if len(bucket) <= 1:
            buckets.append(bucket)
            break
        ranges = [max(c[k] for c in bucket) - min(c[k] for c in bucket) for k in range(3)]
        axis = ranges.index(max(ranges))
        bucket.sort(key=lambda c: c[axis])
        mid = len(bucket) // 2
        buckets.append(bucket[:mid])
        buckets.append(bucket[mid:])
    palette = []
    for bucket in buckets:
        n = max(1, len(bucket))
        palette.append(tuple(sum(c[k] for c in bucket) // n for k in range(3)))
    return palette[:limit]


def nearest(palette: list[tuple[int, int, int]], rgb: tuple[int, int, int]) -> int:
    best_i, best_d = 0, 1 << 30
    r, g, b = rgb
    for i, (pr, pg, pb) in enumerate(palette):
        d = (r - pr) * (r - pr) + (g - pg) * (g - pg) + (b - pb) * (b - pb)
        if d < best_d:
            best_d, best_i = d, i
            if d == 0:
                break
    return best_i


def pack_bg(rgba: bytes, w: int, h: int) -> bytes:
    out = bytearray(w * h * 2)
    for i in range(w * h):
        r, g, b = rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]
        v = rgb565(r, g, b)
        out[i * 2] = v & 255
        out[i * 2 + 1] = v >> 8
    return bytes(out)


def pack_overlay(rgba: bytes) -> bytes:
    rgba = clean_rgba(rgba)
    out = bytearray(len(rgba) // 4 * 3)
    for i in range(len(rgba) // 4):
        r, g, b, a = rgba[i * 4 : i * 4 + 4]
        v = rgb565(r, g, b) if a else 0
        out[i * 3] = v & 255
        out[i * 3 + 1] = v >> 8
        out[i * 3 + 2] = a
    return bytes(out)


def pack_sprite(rgba: bytes) -> tuple[bytes, bytes]:
    rgba = clean_rgba(rgba)
    opaque = []
    for i in range(len(rgba) // 4):
        if rgba[i * 4 + 3] == 0:
            continue
        opaque.append((rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]))
    uniq = list(dict.fromkeys(opaque))
    if len(uniq) <= 256:
        palette = uniq if uniq else [(0, 0, 0)]
    else:
        palette = median_cut(opaque, 256)
    pal_bytes = bytearray()
    for r, g, b in palette:
        v = rgb565(r, g, b)
        pal_bytes += struct.pack("<H", v)
    while len(palette) < 256:
        palette.append((0, 0, 0))
        pal_bytes += b"\x00\x00"
    cache: dict[tuple[int, int, int], int] = {}
    idx = bytearray(len(rgba) // 4)
    alpha = bytearray(len(rgba) // 4)
    for i in range(len(rgba) // 4):
        r, g, b, a = rgba[i * 4 : i * 4 + 4]
        alpha[i] = a
        if a == 0:
            idx[i] = 0
            continue
        key = (r, g, b)
        hit = cache.get(key)
        if hit is None:
            hit = nearest(palette[: max(1, len(uniq) if len(uniq) <= 256 else 256)], key)
            cache[key] = hit
        idx[i] = hit
    return bytes(pal_bytes), bytes(idx + alpha)


def main() -> None:
    blobs = []
    directory = []
    print(f"SRC {SRC}")
    for sheet_id, name, frames, kind in SHEETS:
        path = SRC / name
        w, h, rgba = decode_png(path)
        cell_w = w // frames
        cell_h = h
        if kind == "bg":
            if (w, h) != (410, 502):
                raise SystemExit(f"{name} expected 410x502, got {w}x{h}")
            raw = pack_bg(rgba, w, h)
            pal = b""
            flags = 1
        elif kind == "overlay":
            raw = pack_overlay(rgba)
            pal = b""
            flags = 2
        else:
            pal, raw = pack_sprite(rgba)
            flags = 3
        payload = pal + raw
        comp = raw_deflate(payload)
        if raw_inflate(comp) != payload:
            raise SystemExit(f"roundtrip failed: {name}")
        directory.append((sheet_id, flags, w, h, frames, cell_w, cell_h, len(pal), len(payload), len(comp)))
        blobs.append(comp)
        print(f"  {name:28} {w}x{h} frames={frames} raw={len(payload):7d} def={len(comp):7d}")

    out = bytearray()
    out += b"BTL1"
    out += struct.pack("<HHII", 1, len(SHEETS), 0, 0)
    offset = 16 + 32 * len(SHEETS)
    for sheet_id, flags, w, h, frames, cell_w, cell_h, pal_len, raw_len, def_len in directory:
        rec = struct.pack(
            "<BBHHHHHHIII",
            sheet_id,
            flags,
            w,
            h,
            frames,
            cell_w,
            cell_h,
            pal_len,
            offset,
            def_len,
            raw_len,
        )
        rec += b"\x00" * (32 - len(rec))
        if len(rec) != 32:
            raise SystemExit(f"dir entry size {len(rec)}")
        out += rec
        offset += def_len
    for blob in blobs:
        out += blob
    total = len(out)
    struct.pack_into("<I", out, 8, total)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_bytes(out)
    md5 = hashlib.md5(out).hexdigest()
    print(f"WROTE {OUT} {total:,} B md5={md5}")


if __name__ == "__main__":
    main()
