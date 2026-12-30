#!/usr/bin/env python3
"""Pack v1.3 chick wardrobe sprites (front worn + side worn + 64x64 shop icons)
and per-frame optical-mocap anchors into firmware/assets_vec/chick_wardrobe.bin (WDRB v1).

Uses macOS CoreGraphics/ImageIO via clang (zero external Python deps) and /usr/bin/python3.
"""
import math
import os
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
WARDROBE_DIR = ROOT / "docs" / "design" / "wardrobe"
PACK_PATH = ROOT / "firmware" / "assets_vec" / "chick_alpha_assets.bin"
OUT_BIN = ROOT / "firmware" / "assets_vec" / "chick_wardrobe.bin"

WDRB_MAGIC = 0x42524457  # 'WDRB'
WDRB_VERSION = 2

# Sprite IDs (0..23):
#   0..3   : front hats  (straw, bow_clip, sunglasses, beanie)
#   4..7   : front necks (mint_bow, pink_collar, red_bandana, plaid_scarf)
#   8..11  : side hats   (straw, bow_clip, sunglasses, beanie)
#   12..15 : side necks  (mint_bow, pink_collar, red_bandana, plaid_scarf)
#   16..19 : icon hats   (64x64)
#   20..23 : icon necks  (64x64)
FRONT_SPECS = [
    # (name, sub, slot, dx, dy)
    ("straw",       "wear",    0,  4.0, -39.5),
    ("bow_clip",    "sprites", 0, 33.0, -44.0),
    ("sunglasses",  "sprites", 0,  0.0,  -2.0),
    ("beanie",      "wear",    0,  0.5, -64.5),
    ("mint_bow",    "sprites", 1,  0.0,  24.0),
    ("pink_collar", "wear",    1,  0.0,  31.0),
    ("red_bandana", "wear",    1,  0.0,  41.5),
    ("plaid_scarf", "wear",    1,  0.5,  44.0),
]

SIDE_SPECS = [
    ("straw",       "wear_side", 0, -47.5, -41.5),
    ("bow_clip",    "wear_side", 0, -44.5, -39.5),
    ("sunglasses",  "wear_side", 0, -17.5, -17.5),
    ("beanie",      "wear_side", 0, -46.0, -57.0),
    ("mint_bow",    "wear_side", 1, -14.0,  46.0),
    ("pink_collar", "wear_side", 1, -64.0,  35.5),
    ("red_bandana", "wear_side", 1, -63.0,  23.5),
    ("plaid_scarf", "wear_side", 1, -63.5,  37.0),
]

ICON_NAMES = [
    "straw", "bow_clip", "sunglasses", "beanie",
    "mint_bow", "pink_collar", "red_bandana", "plaid_scarf",
]

PNG_READER_C = r'''
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc < 4) return 1;
    const char *path = argv[1];
    int fit_box = atoi(argv[2]); /* 0 = keep native size, >0 = fit inside fit_box x fit_box */
    const char *out_path = argv[3];

    CFURLRef u = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)path, strlen(path), false);
    CGImageSourceRef s = CGImageSourceCreateWithURL(u, NULL); CFRelease(u);
    if (!s) return 2;
    CGImageRef cg = CGImageSourceCreateImageAtIndex(s, 0, NULL); CFRelease(s);
    if (!cg) return 3;

    int sw = (int)CGImageGetWidth(cg), sh = (int)CGImageGetHeight(cg);
    int dw = sw, dh = sh;
    int ox = 0, oy = 0;
    if (fit_box > 0) {
        dw = fit_box; dh = fit_box;
        float sc = fminf((float)(fit_box - 4) / (float)sw, (float)(fit_box - 4) / (float)sh);
        int rw = (int)roundf(sw * sc), rh = (int)roundf(sh * sc);
        ox = (dw - rw) / 2; oy = (dh - rh) / 2;
        sw = rw; sh = rh;
    }
    uint8_t *buf = calloc((size_t)dw * dh * 4, 1);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(buf, dw, dh, 8, dw * 4, cs,
                                             kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGContextSetInterpolationQuality(ctx, kCGInterpolationHigh);
    CGContextDrawImage(ctx, CGRectMake(ox, oy, sw, sh), cg);
    CGContextRelease(ctx); CGColorSpaceRelease(cs); CGImageRelease(cg);

    /* Un-premultiply RGBA */
    for (int i = 0; i < dw * dh; i++) {
        uint8_t a = buf[i*4+3];
        if (a > 0 && a < 255) {
            buf[i*4+0] = (uint8_t)fmin(255.0, buf[i*4+0] * 255.0 / a);
            buf[i*4+1] = (uint8_t)fmin(255.0, buf[i*4+1] * 255.0 / a);
            buf[i*4+2] = (uint8_t)fmin(255.0, buf[i*4+2] * 255.0 / a);
        }
    }
    FILE *f = fopen(out_path, "wb");
    uint32_t hdr[2] = {(uint32_t)dw, (uint32_t)dh};
    fwrite(hdr, sizeof(uint32_t), 2, f);
    fwrite(buf, 1, (size_t)dw * dh * 4, f);
    fclose(f);
    free(buf);
    return 0;
}
'''


def rgba_to_rgb565a8(w: int, h: int, rgba: bytes) -> bytes:
    n = w * h
    col = bytearray(n * 2)
    alp = bytearray(n)
    for i in range(n):
        r = rgba[i * 4]
        g = rgba[i * 4 + 1]
        b = rgba[i * 4 + 2]
        a = rgba[i * 4 + 3]
        c565 = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
        col[i * 2] = c565 & 0xFF
        col[i * 2 + 1] = (c565 >> 8) & 0xFF
        alp[i] = a
    return bytes(col) + bytes(alp)


def deflate_raw(raw: bytes) -> bytes:
    co = zlib.compressobj(9, zlib.DEFLATED, -15)
    return co.compress(raw) + co.flush()


def compute_all_anchors(pack_bytes: bytes):
    """Extract compact per-frame anchors for all 13 CHIK v3 clips:
    returns list of (clip_flags, [(ex_10, ey_10, rot_10, bx_10, by_10), ...])."""
    def delta_rle(blob, dst):
        i = 0; pos = 0; n = len(blob)
        while i < n:
            ctrl = blob[i]; i += 1
            if ctrl < 0x7f:
                pos += ctrl + 1
            elif ctrl == 0x7f:
                sl = blob[i] | (blob[i + 1] << 8); i += 2; pos += sl
            elif ctrl < 0xc0:
                rl = (ctrl & 0x3f) + 2; v = blob[i]; i += 1
                dst[pos:pos + rl] = bytes([v]) * rl; pos += rl
            else:
                ll = (ctrl & 0x3f) + 1
                dst[pos:pos + ll] = blob[i:i + ll]; i += ll; pos += ll

    out = [None] * 13

    # Front clips 0..7
    for cid in range(8):
        meta = struct.unpack_from("<HHHHHHHHHHHHIIII", pack_bytes, 24 + cid * 40)
        _, _, _, _, cx, cy, cw, ch, fcnt, _, pcnt, _, poff, foff, _, _ = meta
        pal = []
        for i in range(pcnt):
            rgb565, a = struct.unpack_from("<HB", pack_bytes, poff + i * 3)
            pal.append((((rgb565 >> 11) & 31) * 255 // 31,
                        ((rgb565 >> 5) & 63) * 255 // 63,
                        (rgb565 & 31) * 255 // 31, a))
        is_eye = [a > 180 and r < 55 and g < 45 and b < 45 for (r, g, b, a) in pal]
        is_beak = [a > 180 and r > 215 and 85 < g < 168 and b < 62 for (r, g, b, a) in pal]
        is_body = [a > 128 for (r, g, b, a) in pal]

        idx = bytearray(cw * ch)
        raw = []
        last = (123.5, 136.0, 0.0, 123.5, 144.5)
        for f in range(fcnt):
            doff, dsize, _, fflags = struct.unpack_from("<IIHH", pack_bytes, foff + f * 12)
            sl = pack_bytes[doff:doff + dsize]
            rle = zlib.decompress(sl, -15) if (fflags & 2) else sl
            delta_rle(rle, idx)
            bx_s = by_s = b_c = body_x_s = body_c = 0
            top_y = 279
            eye_pts = []
            for y in range(ch):
                sy = cy + y; row = y * cw
                for x in range(cw):
                    pi = idx[row + x]
                    if not pi:
                        continue
                    sx = cx + x
                    if is_body[pi]:
                        if sy < top_y:
                            top_y = sy
                        if sy < 225:
                            body_x_s += sx; body_c += 1
                    if is_beak[pi] and sy < 200:
                        bx_s += sx; by_s += sy; b_c += 1
                    if is_eye[pi] and sy < 205:
                        eye_pts.append((sx, sy))
            bcx = body_x_s / body_c if body_c else last[3]
            bx = bx_s / b_c if b_c >= 10 else bcx
            by = by_s / b_c if b_c >= 10 else (top_y + 80.5)
            l_pts = [(x, y) for (x, y) in eye_pts if x < bx - 6 and abs(y - by) < 35]
            r_pts = [(x, y) for (x, y) in eye_pts if x > bx + 6 and abs(y - by) < 35]
            if len(l_pts) >= 12 and len(r_pts) >= 12:
                lx = sum(x for x, _ in l_pts) / len(l_pts)
                ly = sum(y for _, y in l_pts) / len(l_pts)
                rx = sum(x for x, _ in r_pts) / len(r_pts)
                ry = sum(y for _, y in r_pts) / len(r_pts)
                ex = (lx + rx) * 0.5; ey = (ly + ry) * 0.5
                rot = max(-18.0, min(18.0, math.degrees(math.atan2(ry - ly, rx - lx))))
                cur = (ex, ey, rot, bx, by)
                last = cur
            else:
                cur = (bx, by - 8.5, last[2], bx, by)
            raw.append(cur)

        sm = []
        n = len(raw)
        for i in range(n):
            p = raw[(i - 1) % n]; c = raw[i]; nx = raw[(i + 1) % n]
            rot_s = 0.2 * p[2] + 0.6 * c[2] + 0.2 * nx[2]
            by_neck = c[4]
            if cid == 3:
                # Daytime standing doze (sleep): keep neckwear anchored on chest while hat nods
                by_neck = max(142.0, min(148.5, by_neck))
            sm.append((int(round(c[0] * 10)), int(round(c[1] * 10)),
                       int(round(rot_s * 10)),
                       int(round(c[3] * 10)), int(round(by_neck * 10)), 0))
        out[cid] = (0, sm)

    # Clip 9 = sit_sleep: hide accessories (flags = 4)
    out[9] = (4, [])

    # Clip 8/10 = walk_right / walk_left (pure 90-deg side walk): track eye + beak
    ref_pitch = None
    for cid, mcid in [(8, 10)]:
        meta = struct.unpack_from("<HHHHHHHHHHHHIIII", pack_bytes, 24 + cid * 40)
        _, _, _, _, cx, cy, cw, ch, fcnt, _, pcnt, _, poff, foff, _, _ = meta
        pal = []
        for i in range(pcnt):
            rgb565, a = struct.unpack_from("<HB", pack_bytes, poff + i * 3)
            pal.append((((rgb565 >> 11) & 31) * 255 // 31,
                        ((rgb565 >> 5) & 63) * 255 // 63,
                        (rgb565 & 31) * 255 // 31, a))
        is_eye = [a > 180 and r < 55 and g < 45 and b < 45 for (r, g, b, a) in pal]
        is_beak = [a > 180 and r > 215 and 85 < g < 168 and b < 62 for (r, g, b, a) in pal]

        idx = bytearray(cw * ch)
        raw_s = []
        last_s = (173.0, 136.5, 0.0, 190.5, 145.5)
        for f in range(fcnt):
            doff, dsize, _, fflags = struct.unpack_from("<IIHH", pack_bytes, foff + f * 12)
            sl = pack_bytes[doff:doff + dsize]
            rle = zlib.decompress(sl, -15) if (fflags & 2) else sl
            delta_rle(rle, idx)
            ex_s = ey_s = ec = 0
            beak_pts = []
            for y in range(ch):
                sy = cy + y
                if sy > 238:
                    continue
                row = y * cw
                for x in range(cw):
                    pi = idx[row + x]
                    if not pi:
                        continue
                    sx = cx + x
                    if is_eye[pi]:
                        ex_s += sx; ey_s += sy; ec += 1
                    elif is_beak[pi]:
                        beak_pts.append((sx, sy))
            if ec >= 15:
                ex = ex_s / ec; ey = ey_s / ec
                near_b = [(x, y) for (x, y) in beak_pts if x > ex + 4 and abs(x - ex) < 36 and abs(y - ey) < 36]
                if len(near_b) >= 12:
                    bx = sum(x for x, _ in near_b) / len(near_b)
                    by = sum(y for _, y in near_b) / len(near_b)
                    ang = math.degrees(math.atan2(by - ey, bx - ex))
                    if ref_pitch is None:
                        ref_pitch = ang
                    pitch = max(-25.0, min(55.0, ang - ref_pitch))
                else:
                    bx = ex + 17.5; by = ey + 9.0; pitch = last_s[2]
                cur = (ex, ey, pitch, bx, by)
                last_s = cur
            else:
                cur = last_s
            raw_s.append(cur)

        sm_r, sm_l = [], []
        n = len(raw_s)
        for i in range(n):
            p = raw_s[(i - 1) % n]; c = raw_s[i]; nx = raw_s[(i + 1) % n]
            rot_s = 0.2 * p[2] + 0.6 * c[2] + 0.2 * nx[2]
            sm_r.append((int(round(c[0] * 10)), int(round(c[1] * 10)),
                         int(round(rot_s * 10)),
                         int(round(c[3] * 10)), int(round(c[4] * 10)), 1))
            sm_l.append((int(round((248.0 - c[0]) * 10)), int(round(c[1] * 10)),
                         int(round(-rot_s * 10)),
                         int(round((248.0 - c[3]) * 10)), int(round(c[4] * 10)), 1 | 2))
        out[cid] = (0, sm_r)
        out[mcid] = (0, sm_l)

    # Clip 11/12 = peck_right / peck_left (366 frames, 10 segments generated by render_peck.c):
    # Compute exact mathematical head/neck/mode anchors directly from render_peck.c formulas
    # so 45-deg LOOK/PROFILE_REST, PREEN, closed-eye NOD sleep, TURN, and SHELTER all lock cleanly!
    def ease(x):
        if x <= 0.0: return 0.0
        if x >= 1.0: return 1.0
        return x * x * (3.0 - 2.0 * x)
    def ease_in(x):
        if x <= 0.0: return 0.0
        if x >= 1.0: return 1.0
        return x * x * x
    def ease_out(x):
        if x <= 0.0: return 0.0
        if x >= 1.0: return 1.0
        inv = 1.0 - x
        return 1.0 - inv * inv * inv
    def bell_snappy(f, s, p, e):
        if f <= s or f >= e: return 0.0
        return ease_in((f - s) / (p - s)) if f <= p else (1.0 - ease_out((f - p) / (e - p)))
    def bell_fast_in(f, s, p, e):
        if f <= s or f >= e: return 0.0
        return ease_out((f - s) / (p - s)) if f <= p else (1.0 - ease((f - p) / (e - p)))
    def arc(frame, s, p, e):
        return ease((frame - s) / (p - s)) * ease((e - frame) / (e - p))
    def peck_t_raw(f):
        if f <= 0: return 0.0
        if f < 7: return -0.055 * bell_snappy(f, 0, 4.5, 7)
        if f < 14: return ease_in((f - 7) / 7.0)
        if f <= 15.5: return 1.0
        if f < 21.5: return 1.0 - 0.52 * ease_out((f - 15.5) / 6.0)
        if f < 23: return 0.48 + 0.04 * ease((f - 21.5) / 1.5)
        if f < 26: return 0.52 + 0.48 * ease_in((f - 23) / 3.0)
        if f <= 27.2: return 1.0
        if f < 36: return 1.0 - 1.06 * ease_out((f - 27.2) / 8.8)
        if f < 42: return -0.06 * (1.0 - ease((f - 36) / 6.0))
        return 0.0
    def flutter_hop_raw(i):
        if i <= 3 or i >= 26: return 0.0
        env = ease((i - 3.0) / 5.0) * ease((26.0 - i) / 5.0)
        pulse = 0.5 + 0.5 * math.sin(2.0 * math.pi * (i - 3.0) / 8.0)
        return 4.0 * env * pulse
    def doze_drop_raw(i):
        if i <= 0 or i >= 53: return 0.0
        n1 = 0.14 * bell_fast_in(i, 3, 13, 21)
        n2 = 0.34 * bell_fast_in(i, 19, 38.5, 42.5)
        ov = -0.055 * bell_snappy(i, 41.5, 45.5, 52)
        return n1 + n2 + ov

    peck_r, peck_l = [], []
    for f in range(366):
        t = gaze = front = groom = press = sweep = settle = anim_sq = anim_hop = anim_hdy = 0.0
        if f < 45:
            t = peck_t_raw(f)
            anim_sq = (0.045 * bell_snappy(f, 1, 5, 8) + 0.068 * bell_snappy(f, 13, 15, 19)
                       + 0.052 * bell_snappy(f, 25, 27, 30.5) - 0.032 * bell_snappy(f, 29, 32, 36))
            if f == 0 or f >= 43: t = anim_sq = 0.0
            gaze = 0.0 if (f == 0 or f >= 43) else (-0.10 * bell_snappy(f, 1, 5, 8) - 0.08 * bell_snappy(f, 33, 36.5, 41))
            t = max(-0.06, t)
        elif f < 85:
            i = f - 45
            front = 0.54 * ease(i / 6.0) * ease((39 - i) / 6.0)
            gaze = -0.24 * arc(i, 0, 10, 30) + 0.14 * arc(i, 24, 32, 39)
            anim_sq = -0.022 * arc(i, 4, 16, 28) + 0.020 * arc(i, 26, 33, 39)
            if i == 0 or i == 39: front = gaze = anim_sq = 0.0
        elif f < 115:
            i = f - 85
            phase = ((i - 4) % 10) / 10.0 if (4 <= i < 24) else 0.0
            ki = bell_snappy(i, 5, 8.5, 13) + bell_snappy(i, 15, 18.5, 23)
            t = 0.16 * arc(i, 0, 13, 29) + 0.06 * ki
            anim_sq = 0.045 * ki
            gaze = 0.07 * math.sin(2.0 * math.pi * phase)
            if i == 0 or i == 29: t = anim_sq = gaze = 0.0
        elif f < 180:
            i = f - 115
            groom = ease((i - 4) / 11.0) * ease((54 - i) / 11.0)
            press = arc(i, 14, 19, 26) + arc(i, 28, 33, 43)
            sweep = arc(i, 18, 24, 30) + arc(i, 32, 40, 47)
            anim_sq = 0.025 * press
            if i == 0 or i == 64: groom = press = sweep = anim_sq = 0.0
        elif f < 235:
            i = f - 180
            t = doze_drop_raw(i)
            jolt = bell_snappy(i, 38.5, 41.5, 47.5)
            anim_sq = 0.048 * bell_fast_in(i, 20, 38, 41) - 0.036 * jolt + 0.045 * bell_snappy(i, 45.5, 48.5, 53)
            anim_hop = 2.6 * jolt
            gaze = 0.0 if (i == 0 or i >= 53) else (-0.28 * bell_snappy(i, 39, 42.5, 52))
            if i == 0 or i == 54: t = anim_sq = anim_hop = gaze = 0.0
        elif f < 265:
            i = f - 235
            flap = bell_snappy(i, 2, 5.5, 10) + 1.08 * bell_snappy(i, 9, 13, 18) + 0.92 * bell_snappy(i, 17, 20.5, 25.5)
            hop = flutter_hop_raw(i)
            anim_sq = 0.075 * bell_snappy(i, 0, 2.5, 5.5) - 0.020 * (hop / 4.0) + 0.068 * bell_snappy(i, 22.5, 25.5, 29)
            anim_hop = hop
            anim_hdy = -0.5 * flap
            gaze = 0.0 if (i == 0 or i == 29) else (0.06 * bell_snappy(i, 0, 2.5, 5) - 0.18 * flap)
            if i == 0 or i == 29: anim_sq = anim_hop = anim_hdy = gaze = 0.0
        elif f < 274:
            i = f - 265
            front = ease(i / 8.0)
            anim_sq = 0.045 * arc(i, 0, 4, 8)
            if i == 0 or i == 8: anim_sq = 0.0
        elif f < 350:
            i = f - 274
            front = 0.52 * ease(i / 6.0) * ease((75 - i) / 6.0)
            anim_sq = 0.015 * math.sin(2.0 * math.pi * i / 75.0) * ease(i / 8.0) * ease((75 - i) / 8.0)
            gaze = -0.055 * arc(i, 10, 28, 52)
            if i == 0 or i == 75: front = anim_sq = gaze = 0.0
        else:
            settle = ease((f - 350) / 8.0)
            anim_sq = 0.055 * arc(f - 350, 2, 6, 8) if f < 359 else 0.0
            gaze = -0.07 * settle

        # Exact render_peck.c head center (hx, hy) and tilt
        hx = 129.0 + 46.0 * t + 6.0 * math.sin(math.pi * t) - 4.0 * groom - 2.0 * sweep - 5.0 * front
        hy = 143.0 + 47.0 * t + 8.0 * groom + 5.0 * press + anim_hdy
        tilt = 1.25 * t + gaze + 0.34 * groom + 0.08 * press

        # Apply render_peck.c body squash/hop & shelter settle transform
        def body_xform(px, py):
            if abs(anim_sq) > 1e-4 or abs(anim_hop) > 1e-4:
                sx = 1.0 + anim_sq; sy = 1.0 / sx
                piv_x = 124.0 + 115.0 * max(0.0, t)
                px = piv_x + (px - piv_x) * sx
                py = (248.0 - anim_hop) + (py - 248.0) * sy
            py += 18.0 * settle
            return px, py

        # Switch smoothly to front sprite whenever face is 45-deg / front (TURN, LOOK, PROFILE_REST, PREEN)
        use_front = (front >= 0.36) or (groom >= 0.32)
        if use_front:
            # 45-deg / front two-eye head center: shifts gently right as (1-front) increases
            yaw_off = 12.0 * (1.0 - front) if front > 0 else 7.0
            ex, ey = body_xform(hx + yaw_off * 0.6, hy - 7.0)
            bx, by = body_xform(hx + yaw_off * 0.4, 144.5 + (hy - 143.0) * 0.45)
            rot_deg = math.degrees(tilt) * (0.45 if groom > 0 else 0.65)
            rot_deg = max(-22.0, min(22.0, rot_deg))
            fl_r = 0
            fl_l = 0
        else:
            # True 90-deg side profile: eye is at local (44, -7) rotated by tilt around (hx, hy)
            ct, st = math.cos(tilt), math.sin(tilt)
            sc_h = 1.0 - 0.075 * t
            ex_raw = hx + (44.0 * ct - (-7.0) * st) * sc_h
            ey_raw = hy + (44.0 * st + (-7.0) * ct) * sc_h
            ex, ey = body_xform(ex_raw, ey_raw)
            # Keep neckwear anchored near the neck/chest midpoint during deep pecks/nods
            bx, by = body_xform(190.5 + (hx - 129.0) * 0.48, 145.5 + (hy - 143.0) * 0.48)
            rot_deg = max(-28.0, min(55.0, math.degrees(tilt)))
            fl_r = 1
            fl_l = 1 | 2

        peck_r.append((int(round(ex * 10)), int(round(ey * 10)), int(round(rot_deg * 10)),
                       int(round(bx * 10)), int(round(by * 10)), fl_r))
        peck_l.append((int(round((248.0 - ex) * 10)), int(round(ey * 10)), int(round(-rot_deg * 10)),
                       int(round((248.0 - bx) * 10)), int(round(by * 10)), fl_l))
    out[11] = (0, peck_r)
    out[12] = (0, peck_l)

    return out


def main():
    with tempfile.TemporaryDirectory() as td:
        c_path = os.path.join(td, "png_reader.c")
        exe_path = os.path.join(td, "png_reader")
        raw_out = os.path.join(td, "rgba.bin")
        with open(c_path, "w") as f:
            f.write(PNG_READER_C)
        subprocess.check_call([
            "clang", "-O2", "-framework", "CoreGraphics", "-framework", "ImageIO",
            "-framework", "CoreFoundation", c_path, "-o", exe_path,
        ])

        def load_rgba(png_path: Path, fit_box: int = 0):
            subprocess.check_call([exe_path, str(png_path), str(fit_box), raw_out])
            blob = Path(raw_out).read_bytes()
            w, h = struct.unpack_from("<II", blob, 0)
            return w, h, blob[8:]

        sprites = []
        for name, sub, slot, dx, dy in FRONT_SPECS:
            w, h, rgba = load_rgba(WARDROBE_DIR / sub / f"{name}.png", 0)
            raw565 = rgba_to_rgb565a8(w, h, rgba)
            comp = deflate_raw(raw565)
            sprites.append((w, h, int(round(dx * 10)), int(round(dy * 10)), slot, 0, len(raw565), comp))

        for name, sub, slot, dx, dy in SIDE_SPECS:
            w, h, rgba = load_rgba(WARDROBE_DIR / sub / f"{name}.png", 0)
            raw565 = rgba_to_rgb565a8(w, h, rgba)
            comp = deflate_raw(raw565)
            sprites.append((w, h, int(round(dx * 10)), int(round(dy * 10)), slot, 1, len(raw565), comp))

        for name in ICON_NAMES:
            w, h, rgba = load_rgba(WARDROBE_DIR / "sprites" / f"{name}.png", 64)
            raw565 = rgba_to_rgb565a8(w, h, rgba)
            comp = deflate_raw(raw565)
            sprites.append((w, h, 0, 0, 2, 0, len(raw565), comp))

    pack_bytes = PACK_PATH.read_bytes()
    clip_anchors = compute_all_anchors(pack_bytes)

    sprite_count = len(sprites)
    clip_count = len(clip_anchors)
    max_sprite_bytes = max(s[6] for s in sprites)

    hdr_size = 24
    spr_tbl_size = sprite_count * 24
    payload_off = hdr_size + spr_tbl_size

    payload_buf = bytearray()
    spr_entries = bytearray()
    for w, h, dx10, dy10, slot, flags, raw_sz, comp in sprites:
        doff = payload_off + len(payload_buf)
        payload_buf.extend(comp)
        while len(payload_buf) % 4:
            payload_buf.append(0)
        spr_entries.extend(struct.pack("<HHhhIIIBBH", w, h, dx10, dy10, doff, len(comp), raw_sz, slot, flags, 0))

    anchors_offset = payload_off + len(payload_buf)
    clip_tbl_size = clip_count * 8
    anc_data_off = anchors_offset + clip_tbl_size
    clip_tbl = bytearray()
    anc_data = bytearray()
    for cflags, frames in clip_anchors:
        foff = anc_data_off + len(anc_data)
        clip_tbl.extend(struct.pack("<IHH", foff, len(frames), cflags))
        for ex10, ey10, rot10, bx10, by10, ffl in frames:
            anc_data.extend(struct.pack("<hhhhhH", ex10, ey10, rot10, bx10, by10, ffl))

    total_size = anc_data_off + len(anc_data)
    hdr = struct.pack("<IHHHHIII", WDRB_MAGIC, WDRB_VERSION, sprite_count, clip_count, 0,
                      max_sprite_bytes, anchors_offset, total_size)

    OUT_BIN.write_bytes(hdr + spr_entries + payload_buf + clip_tbl + anc_data)
    print(f"Packed {OUT_BIN}: {total_size} B ({total_size/1024:.1f} KiB) | "
          f"sprites={sprite_count} max_raw={max_sprite_bytes} B | "
          f"anchors={len(anc_data)} B ({sum(len(f) for _, f in clip_anchors)} frames)")


if __name__ == "__main__":
    main()
