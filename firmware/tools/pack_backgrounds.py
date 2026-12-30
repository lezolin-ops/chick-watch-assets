#!/usr/bin/env python3
"""Pack 410x502 PNG runtime backgrounds into CBG1 (RGB565 LE + raw deflate).

Uses macOS CoreGraphics via clang (zero third-party Python packages required)
and verifies byte-for-byte inflate roundtrip for every output file.
"""
import hashlib
import os
import struct
import subprocess
import tempfile
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BG_DIR = os.path.join(ROOT, "assets", "runtime", "backgrounds")
OUT_DIR = os.path.join(ROOT, "firmware", "assets_vec")

BACKGROUNDS = [
    ("bg_coop_day_feed_clock_410x502.png", "bg_coop_day.bin"),
    ("bg_spring_sakura_home_410x502.png",  "bg_spring_sakura.bin"),
    ("bg_autumn_maple_home_410x502.png",   "bg_autumn_maple.bin"),
    ("bg_winter_snow_home_410x502.png",    "bg_winter_snow.bin"),
]

DECODER_C = r"""
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    CFStringRef path = CFStringCreateWithCString(NULL, argv[1], kCFStringEncodingUTF8);
    CFURLRef url = CFURLCreateWithFileSystemPath(NULL, path, kCFURLPOSIXPathStyle, false);
    CGImageSourceRef src = CGImageSourceCreateWithURL(url, NULL);
    CFRelease(url);
    CFRelease(path);
    if (!src) return 3;
    CGImageRef img = CGImageSourceCreateImageAtIndex(src, 0, NULL);
    CFRelease(src);
    if (!img) return 4;
    size_t w = CGImageGetWidth(img), h = CGImageGetHeight(img);
    if (w != 410 || h != 502) { fprintf(stderr, "Bad size %zux%zu\n", w, h); CGImageRelease(img); return 5; }
    unsigned char *rgba = calloc(w * h, 4);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(rgba, w, h, 8, w * 4, cs,
                                             kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(cs);
    CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), img);
    CGContextRelease(ctx);
    CGImageRelease(img);

    unsigned char *rgb565 = malloc(w * h * 2);
    for (size_t i = 0; i < w * h; ++i) {
        unsigned r = rgba[i * 4 + 0];
        unsigned g = rgba[i * 4 + 1];
        unsigned b = rgba[i * 4 + 2];
        unsigned v = ((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3);
        rgb565[i * 2 + 0] = (unsigned char)(v & 0xFFu);
        rgb565[i * 2 + 1] = (unsigned char)((v >> 8) & 0xFFu);
    }
    free(rgba);
    FILE *fp = fopen(argv[2], "wb");
    if (!fp || fwrite(rgb565, 1, w * h * 2, fp) != w * h * 2) { free(rgb565); return 6; }
    fclose(fp);
    free(rgb565);
    return 0;
}
"""


def raw_deflate(data: bytes) -> bytes:
    co = zlib.compressobj(level=9, method=zlib.DEFLATED, wbits=-15)
    return co.compress(data) + co.flush()


def raw_inflate(data: bytes) -> bytes:
    return zlib.decompress(data, -15)


def main() -> None:
    os.makedirs(OUT_DIR, exist_ok=True)
    with tempfile.TemporaryDirectory() as td:
        c_path = os.path.join(td, "png2rgb565.c")
        bin_path = os.path.join(td, "png2rgb565")
        with open(c_path, "w") as f:
            f.write(DECODER_C)
        subprocess.run(
            ["clang", "-O2", c_path, "-framework", "CoreGraphics", "-framework", "ImageIO",
             "-framework", "CoreFoundation", "-o", bin_path],
            check=True,
        )
        total = 0
        for src_name, dst_name in BACKGROUNDS:
            src = os.path.join(BG_DIR, src_name)
            raw_path = os.path.join(td, dst_name + ".raw")
            subprocess.run([bin_path, src, raw_path], check=True)
            raw = open(raw_path, "rb").read()
            assert len(raw) == 410 * 502 * 2
            comp = raw_deflate(raw)
            assert raw_inflate(comp) == raw, f"roundtrip failed for {src_name}"
            blob = struct.pack("<4sHHII", b"CBG1", 410, 502, len(raw), len(comp)) + comp
            dst = os.path.join(OUT_DIR, dst_name)
            with open(dst, "wb") as f:
                f.write(blob)
            total += len(blob)
            md5 = hashlib.md5(blob).hexdigest()[:10]
            print(f"PASS: {dst_name:<22} {len(blob):>7,} B  md5={md5}  <- {src_name}")
        print(f"TOTAL new CBG1 backgrounds: {total:,} B ({total / 1024:.1f} KiB)")


if __name__ == "__main__":
    main()
