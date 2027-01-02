#!/usr/bin/env python3
"""Tiny LVGL 4bpp font for the settings battle row."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "firmware/main/chick_vec/chick_battle_settings_font.c"
FONT = "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc"
CHARS = sorted(set("对战岩石甲虫试玩开始"))

def main() -> None:
    font = ImageFont.truetype(FONT, 24)
    bitmap = []
    descriptors = ["{0}"]
    for ch in CHARS:
        x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
        w, h = max(1, x1 - x0), max(1, y1 - y0)
        image = Image.new("L", (w, h))
        ImageDraw.Draw(image).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
        pixels = [v >> 4 for v in image.getdata()]
        if len(pixels) % 2:
            pixels.append(0)
        descriptors.append(
            "{.bitmap_index=%d,.adv_w=%d,.box_w=%d,.box_h=%d,.ofs_x=%d,.ofs_y=%d}"
            % (len(bitmap), round(font.getlength(ch) * 16), w, h, x0, -y1)
        )
        bitmap.extend((pixels[i] << 4) | pixels[i + 1] for i in range(0, len(pixels), 2))
    start = ord(CHARS[0])
    result = '#include "lvgl.h"\n/* Generated battle settings subset. */\n'
    result += "static const uint8_t bitmap[] = {\n" + ",\n".join(
        ",".join(map(str, bitmap[i : i + 24])) for i in range(0, len(bitmap), 24)
    ) + "};\n"
    result += "static const lv_font_fmt_txt_glyph_dsc_t glyphs[] = {\n" + ",\n".join(descriptors) + "};\n"
    result += "static const uint16_t unicode[] = {" + ",".join(str(ord(c) - start) for c in CHARS) + "};\n"
    result += (
        "static const lv_font_fmt_txt_cmap_t cmap[] = {{.range_start=%d,.range_length=%d,"
        ".glyph_id_start=1,.unicode_list=unicode,.list_length=%d,.type=LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}};\n"
        % (start, ord(CHARS[-1]) - start + 1, len(CHARS))
    )
    result += "static const lv_font_fmt_txt_dsc_t dsc = {.glyph_bitmap=bitmap,.glyph_dsc=glyphs,.cmaps=cmap,.cmap_num=1,.bpp=4};\n"
    result += (
        "const lv_font_t chick_battle_settings_font = {.get_glyph_dsc=lv_font_get_glyph_dsc_fmt_txt,"
        ".get_glyph_bitmap=lv_font_get_bitmap_fmt_txt,.line_height=30,.base_line=5,.dsc=&dsc,"
        ".fallback=&watch_font_24};\n"
    )
    OUT.write_text(result, encoding="utf-8")
    print(f"wrote {OUT} glyphs={len(CHARS)}")

if __name__ == "__main__":
    main()
