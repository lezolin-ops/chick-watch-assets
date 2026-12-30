"""Build a small LVGL 4bpp Chinese subset from a local font, with Latin fallback.
Uses Pillow when available, or macOS CoreText/CoreGraphics via clang as a zero-dep fallback."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('--font', required=True)
p.add_argument('--output', required=True)
p.add_argument('--text', help='Explicit text for a separate subset')
p.add_argument('--name', default='watch_font_24')
p.add_argument('--size', type=int, default=24)
a = p.parse_args()

source = Path(__file__).resolve().parents[1] / 'main'
text = ''.join(
    (source / name).read_text(encoding='utf-8')
    for name in (
        'watch_settings.c',
        'watch_wifi.c',
        'watch_home_clock.c',
        'watch_weather_core.c',
        'watch_weather.c',
        'chick_vec/chick_wardrobe.c',
    )
    if (source / name).exists()
)
if a.text is not None:
    text = a.text
if not a.name.isidentifier():
    p.error('Font name must be an identifier')

# Collect CJK / fullwidth punctuation / ellipsis / middle-dot glyphs not in Montserrat ASCII.
chars = sorted(set(c for c in text if ('\u3000' <= c <= '\uffef') or c in ('…', '·', '—')))


def render_with_pil(font_path, size, glyph_chars):
    from PIL import Image, ImageDraw, ImageFont
    font = ImageFont.truetype(font_path, size)
    bitmap = []
    descriptors = ['{0}']
    for char in glyph_chars:
        x0, y0, x1, y1 = font.getbbox(char, anchor='ls')
        w, h = x1 - x0, y1 - y0
        image = Image.new('L', (max(1, w), max(1, h)))
        ImageDraw.Draw(image).text((-x0, -y0), char, font=font, fill=255, anchor='ls')
        pixels = [v >> 4 for v in image.getdata()]
        if len(pixels) % 2:
            pixels.append(0)
        descriptors.append(
            '{.bitmap_index=%d,.adv_w=%d,.box_w=%d,.box_h=%d,.ofs_x=%d,.ofs_y=%d}'
            % (len(bitmap), round(font.getlength(char) * 16), w, h, x0, -y1)
        )
        bitmap.extend((pixels[i] << 4) | pixels[i + 1] for i in range(0, len(pixels), 2))
    return bitmap, descriptors


CORETEXT_HELPER_C = r'''
#include <CoreText/CoreText.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void render_glyph(CTFontRef font, uint32_t cp) {
    UniChar utf16[2];
    CFIndex len = 1;
    utf16[0] = (UniChar)cp;
    CGGlyph glyph = 0;
    if (!CTFontGetGlyphsForCharacters(font, utf16, &glyph, len) || glyph == 0) {
        fprintf(stderr, "missing glyph U+%04X\n", cp);
        exit(2);
    }
    CGSize adv = {0, 0};
    CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, &glyph, &adv, 1);
    CGRect bbox = CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationHorizontal, &glyph, NULL, 1);

    int x0 = (int)floor(bbox.origin.x);
    int y0 = (int)floor(bbox.origin.y);
    int x1 = (int)ceil(bbox.origin.x + bbox.size.width);
    int y1 = (int)ceil(bbox.origin.y + bbox.size.height);
    int w = x1 - x0;
    int h = y1 - y0;
    if (w < 1) w = 1;
    if (h < 1) h = 1;

    uint8_t *buf = (uint8_t *)calloc((size_t)(w * h), 1);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceGray();
    CGContextRef ctx = CGBitmapContextCreate(buf, (size_t)w, (size_t)h, 8, (size_t)w, cs, kCGImageAlphaNone);
    CGContextSetAllowsAntialiasing(ctx, true);
    CGContextSetShouldAntialias(ctx, true);
    CGContextSetGrayFillColor(ctx, 1.0, 1.0);
    CGPoint pos = CGPointMake(-x0, -y0);
    CTFontDrawGlyphs(font, &glyph, &pos, 1, ctx);
    CGContextRelease(ctx);
    CGColorSpaceRelease(cs);

    int adv_w = (int)llround(adv.width * 16.0);
    printf("{\"cp\":%u,\"adv_w\":%d,\"w\":%d,\"h\":%d,\"ofs_x\":%d,\"ofs_y\":%d,\"px\":[",
           cp, adv_w, w, h, x0, y0);
    /* CoreGraphics origin is bottom-left; buffer row 0 is top of image. */
    for (int i = 0; i < w * h; ++i) {
        if (i) putchar(',');
        printf("%u", (unsigned)(buf[i] >> 4));
    }
    printf("]}\n");
    free(buf);
}

int main(int argc, char **argv) {
    if (argc < 4) return 1;
    const char *font_path = argv[1];
    double size = atof(argv[2]);
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)font_path, (CFIndex)strlen(font_path), false);
    CFArrayRef descs = CTFontManagerCreateFontDescriptorsFromURL(url);
    CFRelease(url);
    if (!descs || CFArrayGetCount(descs) == 0) {
        fprintf(stderr, "failed to load font: %s\n", font_path);
        return 1;
    }
    CTFontDescriptorRef desc = (CTFontDescriptorRef)CFArrayGetValueAtIndex(descs, 0);
    CTFontRef font = CTFontCreateWithFontDescriptor(desc, size, NULL);
    CFRelease(descs);
    for (int i = 3; i < argc; ++i) {
        render_glyph(font, (uint32_t)strtoul(argv[i], NULL, 10));
    }
    CFRelease(font);
    return 0;
}
'''


def render_with_coretext(font_path, size, glyph_chars):
    with tempfile.TemporaryDirectory() as td:
        src = Path(td) / 'ct_font.c'
        exe = Path(td) / 'ct_font'
        src.write_text(CORETEXT_HELPER_C, encoding='utf-8')
        subprocess.run(
            ['clang', '-O2', str(src), '-framework', 'CoreText', '-framework', 'CoreGraphics',
             '-framework', 'CoreFoundation', '-lm', '-o', str(exe)],
            check=True,
        )
        cmd = [str(exe), font_path, str(size)] + [str(ord(c)) for c in glyph_chars]
        out = subprocess.check_output(cmd, text=True)
    bitmap = []
    descriptors = ['{0}']
    for line in out.splitlines():
        if not line.strip():
            continue
        item = json.loads(line)
        pixels = item['px']
        if len(pixels) % 2:
            pixels.append(0)
        descriptors.append(
            '{.bitmap_index=%d,.adv_w=%d,.box_w=%d,.box_h=%d,.ofs_x=%d,.ofs_y=%d}'
            % (len(bitmap), item['adv_w'], item['w'], item['h'], item['ofs_x'], item['ofs_y'])
        )
        bitmap.extend((pixels[i] << 4) | pixels[i + 1] for i in range(0, len(pixels), 2))
    return bitmap, descriptors


try:
    import PIL  # noqa: F401
    bitmap, descriptors = render_with_pil(a.font, a.size, chars)
except ModuleNotFoundError:
    bitmap, descriptors = render_with_coretext(a.font, a.size, chars)

start = ord(chars[0])
result = '#include "lvgl.h"\n/* Generated subset: run firmware/tools/generate_settings_font.py. */\n'
result += 'static const uint8_t bitmap[] = {\n' + ',\n'.join(','.join(map(str, bitmap[i:i + 24])) for i in range(0, len(bitmap), 24)) + '};\n'
result += 'static const lv_font_fmt_txt_glyph_dsc_t glyphs[] = {\n' + ',\n'.join(descriptors) + '};\n'
result += 'static const uint16_t unicode[] = {' + ','.join(str(ord(c) - start) for c in chars) + '};\n'
result += 'static const lv_font_fmt_txt_cmap_t cmap[] = {{.range_start=%d,.range_length=%d,.glyph_id_start=1,.unicode_list=unicode,.list_length=%d,.type=LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}};\n' % (start, ord(chars[-1]) - start + 1, len(chars))
result += 'static const lv_font_fmt_txt_dsc_t dsc = {.glyph_bitmap=bitmap,.glyph_dsc=glyphs,.cmaps=cmap,.cmap_num=1,.bpp=4};\n'
result += 'const lv_font_t watch_font_24 = {.get_glyph_dsc=lv_font_get_glyph_dsc_fmt_txt,.get_glyph_bitmap=lv_font_get_bitmap_fmt_txt,.line_height=30,.base_line=5,.dsc=&dsc,.fallback=&lv_font_montserrat_24};\n'
result = result.replace('.line_height=30', '.line_height=%d' % (a.size + 6)).replace('&lv_font_montserrat_24', '&lv_font_montserrat_%d' % a.size)
result = result.replace('const lv_font_t watch_font_24 =', f'const lv_font_t {a.name} =')
Path(a.output).write_text(result, encoding='utf-8')
print(f'{len(chars)} glyphs, {len(bitmap)} bitmap bytes')
