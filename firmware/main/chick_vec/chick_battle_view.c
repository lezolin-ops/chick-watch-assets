#include "chick_battle_view.h"
#include "chick_battle_font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#define battle_alloc(n) heap_caps_malloc((n), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define battle_free(p) heap_caps_free(p)
#else
#define battle_alloc(n) malloc(n)
#define battle_free(p) free(p)
#endif

static inline uint16_t blend565(uint16_t dst, uint16_t src, uint8_t a)
{
    if (a >= 250) return src;
    if (a == 0) return dst;
    uint32_t ia = 256u - a;
    uint32_t sr = (src >> 11) & 31u, sg = (src >> 5) & 63u, sb = src & 31u;
    uint32_t dr = (dst >> 11) & 31u, dg = (dst >> 5) & 63u, db = dst & 31u;
    uint32_t r = (sr * a + dr * ia) >> 8;
    uint32_t g = (sg * a + dg * ia) >> 8;
    uint32_t b = (sb * a + db * ia) >> 8;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static void put_px(uint16_t *fb, int x, int y, uint16_t c, uint8_t a)
{
    if ((unsigned)x >= CHICK_BATTLE_W || (unsigned)y >= CHICK_BATTLE_H || a == 0) return;
    uint16_t *p = &fb[y * CHICK_BATTLE_W + x];
    *p = blend565(*p, c, a);
}

static void fill_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c, uint8_t a)
{
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx)
            put_px(fb, xx, yy, c, a);
}

static void fill_round(uint16_t *fb, int x, int y, int w, int h, int r, uint16_t c)
{
    for (int yy = 0; yy < h; ++yy) {
        for (int xx = 0; xx < w; ++xx) {
            int dx = 0, dy = 0;
            if (xx < r && yy < r) { dx = r - xx; dy = r - yy; }
            else if (xx >= w - r && yy < r) { dx = xx - (w - r - 1); dy = r - yy; }
            else if (xx < r && yy >= h - r) { dx = r - xx; dy = yy - (h - r - 1); }
            else if (xx >= w - r && yy >= h - r) { dx = xx - (w - r - 1); dy = yy - (h - r - 1); }
            if (dx * dx + dy * dy > r * r) continue;
            put_px(fb, x + xx, y + yy, c, 230);
        }
    }
}

static void draw_circle_fill(uint16_t *fb, int cx, int cy, int r, uint16_t c, uint8_t a)
{
    int r2 = r * r;
    for (int dy = -r; dy <= r; ++dy) {
        int yy = cy + dy;
        if ((unsigned)yy >= CHICK_BATTLE_H) continue;
        for (int dx = -r; dx <= r; ++dx) {
            if (dx * dx + dy * dy <= r2) put_px(fb, cx + dx, yy, c, a);
        }
    }
}

static void draw_ring(uint16_t *fb, int cx, int cy, int r, int thick, uint16_t c, uint8_t a)
{
    int r_in = r - thick;
    if (r_in < 0) r_in = 0;
    int r_out2 = r * r;
    int r_in2 = r_in * r_in;
    for (int dy = -r; dy <= r; ++dy) {
        int yy = cy + dy;
        if ((unsigned)yy >= CHICK_BATTLE_H) continue;
        int dy2 = dy * dy;
        for (int dx = -r; dx <= r; ++dx) {
            int d2 = dx * dx + dy2;
            if (d2 >= r_in2 && d2 <= r_out2) put_px(fb, cx + dx, yy, c, a);
        }
    }
}

/* Bold 26x26 directional arrow for swipe cue (RIGHT/LEFT/UP/DOWN). */
static void draw_dir_arrow(uint16_t *fb, int cx, int cy, chick_battle_dir_t dir, uint16_t c)
{
    if (dir == CHICK_BATTLE_DIR_RIGHT) {
        fill_rect(fb, cx - 13, cy - 3, 18, 7, c, 255);
        for (int i = 0; i <= 11; ++i)
            fill_rect(fb, cx + 2 + i, cy - (11 - i), 1, 2 * (11 - i) + 1, c, 255);
    } else if (dir == CHICK_BATTLE_DIR_LEFT) {
        fill_rect(fb, cx - 5, cy - 3, 18, 7, c, 255);
        for (int i = 0; i <= 11; ++i)
            fill_rect(fb, cx - 2 - i, cy - (11 - i), 1, 2 * (11 - i) + 1, c, 255);
    } else if (dir == CHICK_BATTLE_DIR_UP) {
        fill_rect(fb, cx - 3, cy - 5, 7, 18, c, 255);
        for (int i = 0; i <= 11; ++i)
            fill_rect(fb, cx - (11 - i), cy - 2 - i, 2 * (11 - i) + 1, 1, c, 255);
    } else if (dir == CHICK_BATTLE_DIR_DOWN) {
        fill_rect(fb, cx - 3, cy - 13, 7, 18, c, 255);
        for (int i = 0; i <= 11; ++i)
            fill_rect(fb, cx - (11 - i), cy + 2 + i, 2 * (11 - i) + 1, 1, c, 255);
    }
}

static const chick_battle_glyph_t *find_glyph(uint32_t cp)
{
    for (int i = 0; i < CHICK_BATTLE_GLYPH_COUNT; ++i)
        if (chick_battle_glyphs[i].cp == cp) return &chick_battle_glyphs[i];
    return NULL;
}

static uint32_t utf8_next(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    if (*p < 0x80) { (*s)++; return *p; }
    if ((*p & 0xE0) == 0xC0) { uint32_t c = ((*p & 31) << 6) | (p[1] & 63); *s += 2; return c; }
    if ((*p & 0xF0) == 0xE0) { uint32_t c = ((*p & 15) << 12) | ((p[1] & 63) << 6) | (p[2] & 63); *s += 3; return c; }
    (*s)++;
    return '?';
}

static void draw_text(uint16_t *fb, int x, int y, const char *text, uint16_t color)
{
    int cx = x;
    while (text && *text) {
        uint32_t cp = utf8_next(&text);
        const chick_battle_glyph_t *g = find_glyph(cp);
        if (!g) { cx += 8; continue; }
        int row_bytes = (g->w + 7) / 8;
        for (int yy = 0; yy < g->h; ++yy) {
            for (int xx = 0; xx < g->w; ++xx) {
                uint8_t byte = chick_battle_font_bits[g->off + yy * row_bytes + (xx >> 3)];
                if (byte & (0x80 >> (xx & 7)))
                    put_px(fb, cx + g->ox + xx, y + g->oy + yy, color, 255);
            }
        }
        cx += g->w + 1;
    }
}

static uint16_t s_pal_cache[256]; /* 512 B internal SRAM palette cache for fast blit */

static void blit_sheet(uint16_t *fb, const chick_battle_sheet_t *sheet, int frame,
                       int dx, int dy, int dw, int dh, bool flash)
{
    if (!sheet || !sheet->pixels || dw <= 0 || dh <= 0) return;
    if (frame < 0 || frame >= (int)sheet->frames) return;

    int x0 = dx < 0 ? -dx : 0;
    int y0 = dy < 0 ? -dy : 0;
    int x1 = (dx + dw > CHICK_BATTLE_W) ? (CHICK_BATTLE_W - dx) : dw;
    int y1 = (dy + dh > CHICK_BATTLE_H) ? (CHICK_BATTLE_H - dy) : dh;
    if (x0 >= x1 || y0 >= y1) return;

    if (sheet->flags == 3u) {
        const uint8_t *pal_raw = sheet->pixels;
        uint32_t pal_n = sheet->pal_count <= 256u ? sheet->pal_count : 256u;
        for (uint32_t i = 0; i < pal_n; ++i)
            s_pal_cache[i] = (uint16_t)(pal_raw[i * 2u] | ((uint16_t)pal_raw[i * 2u + 1u] << 8));
        const uint8_t *idx_base = pal_raw + (size_t)sheet->pal_count * 2u;
        const uint8_t *a_base = idx_base + (size_t)sheet->w * sheet->h;
        size_t fx_off = (size_t)frame * sheet->cell_w;
        uint32_t sx_step = ((uint32_t)sheet->cell_w << 16) / (uint32_t)dw;
        uint32_t sy_step = ((uint32_t)sheet->cell_h << 16) / (uint32_t)dh;
        uint32_t sy_fp = (uint32_t)y0 * sy_step;
        for (int y = y0; y < y1; ++y, sy_fp += sy_step) {
            uint32_t sy = sy_fp >> 16;
            if (sy >= sheet->h) continue;
            size_t row_off = (size_t)sy * sheet->w + fx_off;
            const uint8_t *row_i = idx_base + row_off;
            const uint8_t *row_a = a_base + row_off;
            uint16_t *fb_row = fb + (size_t)(dy + y) * CHICK_BATTLE_W + dx;
            uint32_t sx_fp = (uint32_t)x0 * sx_step;
            for (int x = x0; x < x1; ++x, sx_fp += sx_step) {
                uint32_t sx = sx_fp >> 16;
                uint8_t a = row_a[sx];
                if (a == 0) continue;
                uint16_t c = flash ? 0xFFFFu : s_pal_cache[row_i[sx]];
                fb_row[x] = (a >= 250) ? c : blend565(fb_row[x], c, a);
            }
        }
        return;
    }

    for (int y = y0; y < y1; ++y) {
        int sy = y * sheet->cell_h / dh;
        for (int x = x0; x < x1; ++x) {
            int sx = x * sheet->cell_w / dw;
            uint16_t c;
            uint8_t a;
            if (!chick_battle_sheet_sample(sheet, frame, sx, sy, &c, &a)) continue;
            if (flash) c = 0xFFFF;
            put_px(fb, dx + x, dy + y, c, a);
        }
    }
}

static int anim_frame(uint32_t now, uint16_t frames, uint16_t ms)
{
    if (frames == 0) return 0;
    return (int)((now / ms) % frames);
}

bool chick_battle_view_init(chick_battle_view_t *view, lv_obj_t *parent, const uint8_t *blob, size_t blob_len)
{
    memset(view, 0, sizeof(*view));
    if (!chick_battle_pack_init(&view->pack, blob, blob_len)) return false;
    view->layer = lv_obj_create(parent);
    lv_obj_remove_style_all(view->layer);
    lv_obj_set_size(view->layer, CHICK_BATTLE_W, CHICK_BATTLE_H);
    lv_obj_set_pos(view->layer, 0, 0);
    lv_obj_set_style_bg_opa(view->layer, LV_OPA_COVER, 0);
    lv_obj_set_clickable(view->layer, false);
    lv_obj_set_scrollable(view->layer, false);
    lv_obj_set_hidden(view->layer, true);
    view->image = lv_image_create(view->layer);
    lv_obj_set_pos(view->image, 0, 0);
    lv_obj_set_size(view->image, CHICK_BATTLE_W, CHICK_BATTLE_H);
    lv_obj_set_clickable(view->image, false);
    return true;
}

void chick_battle_view_bind(chick_battle_view_t *view, const chick_battle_t *battle)
{
    view->battle = battle;
}

bool chick_battle_view_show(chick_battle_view_t *view)
{
    if (!view->fb) {
        view->fb = (uint16_t *)battle_alloc(CHICK_BATTLE_W * CHICK_BATTLE_H * 2u);
        if (!view->fb) return false;
    }
    if (!chick_battle_assets_load(&view->assets, &view->pack)) {
        battle_free(view->fb);
        view->fb = NULL;
        return false;
    }
    memset(&view->dsc, 0, sizeof(view->dsc));
    view->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    view->dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    view->dsc.header.w = CHICK_BATTLE_W;
    view->dsc.header.h = CHICK_BATTLE_H;
    view->dsc.header.stride = CHICK_BATTLE_W * 2;
    view->dsc.data = (const uint8_t *)view->fb;
    view->dsc.data_size = CHICK_BATTLE_W * CHICK_BATTLE_H * 2u;
    lv_image_set_src(view->image, &view->dsc);
    lv_obj_set_hidden(view->layer, false);
    lv_obj_move_foreground(view->layer);
    lv_obj_invalidate(view->layer);
    view->bg_drawn = false;
    view->hud_hash = 0;
    view->visible = true;
    return true;
}

void chick_battle_view_hide(chick_battle_view_t *view)
{
    if (!view) return;
    if (view->image) lv_image_set_src(view->image, NULL);
    if (view->layer) lv_obj_set_hidden(view->layer, true);
    chick_battle_assets_free(&view->assets);
    if (view->fb) {
        battle_free(view->fb);
        view->fb = NULL;
    }
    view->bg_drawn = false;
    view->hud_hash = 0;
    view->visible = false;
}

void chick_battle_view_deinit(chick_battle_view_t *view)
{
    chick_battle_view_hide(view);
}

void chick_battle_view_draw(chick_battle_view_t *view)
{
    if (!view || !view->visible || !view->fb || !view->battle || !view->assets.loaded) return;
    const chick_battle_t *b = view->battle;
    uint16_t *fb = view->fb;
    int shake_x = 0, shake_y = 0;
    if (b->shake_ms) {
        shake_x = ((int)(b->now_ms / 16) & 1) ? b->shake_px : -b->shake_px;
        shake_y = ((int)(b->now_ms / 21) & 1) ? (b->shake_px / 2) : -(b->shake_px / 2);
    }

    enum {
        PLAY_Y0 = 164,
        PLAY_Y1 = 380,
        HUD_TOP_Y0 = 20,
        HUD_TOP_Y1 = 74,
        HUD_BOT_Y0 = 420,
        HUD_BOT_Y1 = 486
    };

    int energy_q = (int)(b->energy * 20.0f);
    uint32_t hud_hash = ((uint32_t)(b->boss_hp & 0x1FF) << 0) |
                        ((uint32_t)(b->posture & 0xF) << 9) |
                        ((uint32_t)(b->player_hp & 0xFF) << 13) |
                        ((uint32_t)(energy_q & 0x7F) << 21) |
                        ((uint32_t)(b->form & 0x3) << 28) |
                        ((uint32_t)(b->mode == CHICK_BATTLE_MODE_VICTORY ||
                                    b->mode == CHICK_BATTLE_MODE_DEFEAT) << 30);
    bool full_frame = !view->bg_drawn;
    bool hud_dirty = full_frame || (hud_hash != view->hud_hash);

    if (full_frame) {
        memcpy(fb, view->assets.bg_baked, view->assets.bg_bytes);
        fill_round(fb, CHICK_BATTLE_BACK_X, CHICK_BATTLE_BACK_Y, CHICK_BATTLE_BACK_W, CHICK_BATTLE_BACK_H, 10, 0x2124);
        draw_text(fb, CHICK_BATTLE_BACK_X + 10, CHICK_BATTLE_BACK_Y + 10, "返回", 0xFFF6);
        view->bg_drawn = true;
    } else {
        /* Restore only the active playfield strip (~43% of screen) from pre-baked BG. */
        memcpy(fb + (size_t)PLAY_Y0 * CHICK_BATTLE_W,
               view->assets.bg_baked + (size_t)PLAY_Y0 * CHICK_BATTLE_W,
               (size_t)(PLAY_Y1 - PLAY_Y0) * CHICK_BATTLE_W * 2u);
        if (hud_dirty) {
            memcpy(fb + (size_t)HUD_TOP_Y0 * CHICK_BATTLE_W,
                   view->assets.bg_baked + (size_t)HUD_TOP_Y0 * CHICK_BATTLE_W,
                   (size_t)(HUD_TOP_Y1 - HUD_TOP_Y0) * CHICK_BATTLE_W * 2u);
            memcpy(fb + (size_t)HUD_BOT_Y0 * CHICK_BATTLE_W,
                   view->assets.bg_baked + (size_t)HUD_BOT_Y0 * CHICK_BATTLE_W,
                   (size_t)(HUD_BOT_Y1 - HUD_BOT_Y0) * CHICK_BATTLE_W * 2u);
            fill_round(fb, CHICK_BATTLE_BACK_X, CHICK_BATTLE_BACK_Y, CHICK_BATTLE_BACK_W, CHICK_BATTLE_BACK_H, 10, 0x2124);
            draw_text(fb, CHICK_BATTLE_BACK_X + 10, CHICK_BATTLE_BACK_Y + 10, "返回", 0xFFF6);
        }
    }

    int chick_sheet = CHICK_BATTLE_SHEET_S1_IDLE;
    int chick_frames = 8;
    if (b->form == 2) {
        if (b->chick_pose == 1) { chick_sheet = CHICK_BATTLE_SHEET_S2_GUARD; chick_frames = 4; }
        else if (b->chick_pose == 2) { chick_sheet = CHICK_BATTLE_SHEET_S2_ATTACK; chick_frames = 6; }
        else if (b->chick_pose == 4) { chick_sheet = CHICK_BATTLE_SHEET_S2_ULT; chick_frames = 6; }
        else { chick_sheet = CHICK_BATTLE_SHEET_S2_IDLE; chick_frames = 8; }
    } else {
        if (b->chick_pose == 1) { chick_sheet = CHICK_BATTLE_SHEET_S1_GUARD; chick_frames = 4; }
        else if (b->chick_pose == 2) { chick_sheet = CHICK_BATTLE_SHEET_S1_ATTACK; chick_frames = 6; }
        else if (b->chick_pose == 3) { chick_sheet = CHICK_BATTLE_SHEET_S1_HURT; chick_frames = 4; }
        else { chick_sheet = CHICK_BATTLE_SHEET_S1_IDLE; chick_frames = 8; }
    }
    int beetle_sheet = CHICK_BATTLE_SHEET_BEETLE_IDLE;
    int beetle_frames = 6;
    if (b->beetle_pose == 1) beetle_sheet = CHICK_BATTLE_SHEET_BEETLE_WINDUP;
    else if (b->beetle_pose == 2) beetle_sheet = CHICK_BATTLE_SHEET_BEETLE_ATTACK;
    else if (b->beetle_pose == 3) beetle_sheet = CHICK_BATTLE_SHEET_BEETLE_HURT;
    else if (b->beetle_pose == 4) { beetle_sheet = CHICK_BATTLE_SHEET_BEETLE_ROLL; beetle_frames = 4; }

    int chick_frame = (b->chick_pose == 0) ? anim_frame(b->now_ms, (uint16_t)chick_frames, 90)
                                          : anim_frame(b->now_ms, (uint16_t)chick_frames, 50);
    int beetle_frame = anim_frame(b->now_ms, (uint16_t)beetle_frames, b->beetle_pose == 4 ? 60 : 100);

    int chick_draw = 150;
    int beetle_draw = 168;
    blit_sheet(fb, chick_battle_assets_get_sheet(&view->assets, (uint8_t)chick_sheet), chick_frame,
               b->chick_x - chick_draw / 2 + shake_x, b->chick_y - chick_draw + 28 + shake_y,
               chick_draw, chick_draw, b->flash_ms > 40 && b->chick_pose == 3);
    blit_sheet(fb, chick_battle_assets_get_sheet(&view->assets, (uint8_t)beetle_sheet), beetle_frame,
               b->beetle_x - beetle_draw / 2 + shake_x, b->beetle_y - beetle_draw + 36 + shake_y,
               beetle_draw, beetle_draw, b->flash_ms > 0);

    if (b->boulder_live) {
        blit_sheet(fb, chick_battle_assets_get_sheet(&view->assets, CHICK_BATTLE_SHEET_BEETLE_ROLL),
                   anim_frame(b->now_ms, 4, 50),
                   b->boulder_x - 40, 292, 80, 80, false);
    }
    if (b->vfx_ms) {
        int vf = anim_frame(b->now_ms, 4, 40);
        int sid = b->vfx_kind == 2 ? CHICK_BATTLE_SHEET_VFX_PARRY : CHICK_BATTLE_SHEET_VFX_SLASH;
        blit_sheet(fb, chick_battle_assets_get_sheet(&view->assets, (uint8_t)sid), vf, 150, 250, 120, 120, false);
    }
    if (b->unblockable && (b->mode == CHICK_BATTLE_MODE_TELL || b->mode == CHICK_BATTLE_MODE_RING)) {
        fill_rect(fb, 70, 330, 270, 10, 0xC986, 180);
        draw_text(fb, 194, 192, "危", 0xF800);
    }
    if ((b->mode == CHICK_BATTLE_MODE_TELL || b->mode == CHICK_BATTLE_MODE_RING) &&
        b->expect_dir != CHICK_BATTLE_DIR_NONE) {
        const int cx = 205, cy = 268;
        const int r_target = 23;
        const int r_max = 56;
        uint16_t base_col = b->unblockable ? 0xF800 : 0xFFE0;
        draw_circle_fill(fb, cx, cy, r_target - 2, 0x10A2, 200);
        draw_ring(fb, cx, cy, r_target, 3, b->unblockable ? 0xF800 : 0xFFFF, 235);
        draw_dir_arrow(fb, cx, cy, b->expect_dir, base_col);
        if (b->mode == CHICK_BATTLE_MODE_TELL) {
            draw_ring(fb, cx, cy, r_max, 3, base_col, 130);
        } else if (b->ring_dur) {
            int p = (int)b->ring_ms * 100 / (int)b->ring_dur;
            if (p > 100) p = 100;
            int r = r_max - (r_max - r_target) * p / 100;
            int rem = (int)b->ring_dur - (int)b->ring_ms;
            bool in_perfect = (rem <= CHICK_BATTLE_PERFECT_MS);
            uint16_t ring_col = in_perfect ? (b->unblockable ? 0xFBE0 : 0x07FF) : base_col;
            draw_ring(fb, cx, cy, r, 4, ring_col, 245);
        }
    }

    if (b->mode == CHICK_BATTLE_MODE_STAGGER) {
        draw_text(fb, 90, 200, "连点猛攻", 0xFFE0);
        draw_text(fb, 90, 220, "下划回血", 0x87F0);
    }
    if (b->mode == CHICK_BATTLE_MODE_ULT) {
        char seq[16];
        const char *arrow[] = {"?", "→", "←", "↑", "↓"};
        snprintf(seq, sizeof(seq), "%s %s %s",
                 arrow[b->qte_seq[0] < 5 ? b->qte_seq[0] : 0],
                 arrow[b->qte_seq[1] < 5 ? b->qte_seq[1] : 0],
                 arrow[b->qte_seq[2] < 5 ? b->qte_seq[2] : 0]);
        draw_text(fb, 140, 210, seq, 0xFFE0);
    }
    if (b->popup_ms && b->popup[0])
        draw_text(fb, 150, 180, b->popup, 0xFFF6);

    if (hud_dirty) {
        /* Diagonal HUD */
        fill_round(fb, 156, 24, 176, 46, 8, 0x18C3);
        draw_text(fb, 162, 28, "岩石甲虫", 0xFFF6);
        char hp[16];
        snprintf(hp, sizeof(hp), "%d/%d", b->boss_hp, CHICK_BATTLE_BOSS_HP);
        draw_text(fb, 250, 28, hp, 0xFFF6);
        int bw = 160 * b->boss_hp / CHICK_BATTLE_BOSS_HP;
        fill_rect(fb, 162, 46, 160, 8, 0x3186, 220);
        fill_rect(fb, 162, 46, bw, 8, b->boss_hp > 120 ? 0xC2C8 : 0xD4C8, 255);
        int pip_w = (160 - 12) / CHICK_BATTLE_POSTURE_MAX;
        for (int i = 0; i < CHICK_BATTLE_POSTURE_MAX; ++i)
            fill_rect(fb, 162 + i * (pip_w + 4), 58, pip_w, 6, i < b->posture ? 0xE5E8 : 0x3186, 230);

        fill_round(fb, 28, 424, 220, 58, 8, 0x18C3);
        draw_text(fb, 36, 428, "HP", 0xFFF6);
        snprintf(hp, sizeof(hp), "%d/%d", b->player_hp, CHICK_BATTLE_PLAYER_HP);
        draw_text(fb, 150, 428, hp, 0xFFF6);
        int pw = 150 * b->player_hp / CHICK_BATTLE_PLAYER_HP;
        fill_rect(fb, 36, 446, 150, 8, 0x3186, 220);
        fill_rect(fb, 36, 446, pw, 8, b->player_hp > 28 ? 0x85E8 : 0xD4C8, 255);
        for (int i = 0; i < 3; ++i) {
            int filled = b->energy >= (float)(i + 1) - 0.01f;
            int half = !filled && b->energy >= (float)i + 0.5f;
            uint16_t col = filled || half ? (b->form == 2 ? 0xFDC0 : 0x67F9) : 0x3186;
            fill_rect(fb, 36 + i * 50, 460, 44, 10, col, 240);
        }
        /* 3 skill medals */
        for (int i = 0; i < 3; ++i)
            fill_round(fb, 196 + i * 22, 458, 18, 18, 8, 0x4A69);

        bool evolve = b->form == 1 && b->energy >= 2.99f;
        bool ult = b->form == 2 && b->energy > 0.01f;
        if (evolve || ult) {
            fill_round(fb, CHICK_BATTLE_BTN_X, CHICK_BATTLE_BTN_Y, CHICK_BATTLE_BTN_W, CHICK_BATTLE_BTN_H, 12,
                       evolve ? 0x05F7 : 0xFB20);
            draw_text(fb, CHICK_BATTLE_BTN_X + 28, CHICK_BATTLE_BTN_Y + 12, evolve ? "进化" : "必杀", 0xFFFF);
        }
        if (b->mode == CHICK_BATTLE_MODE_VICTORY || b->mode == CHICK_BATTLE_MODE_DEFEAT) {
            fill_round(fb, CHICK_BATTLE_RETRY_X, CHICK_BATTLE_RETRY_Y, CHICK_BATTLE_RETRY_W, CHICK_BATTLE_RETRY_H, 12, 0x3A08);
            draw_text(fb, CHICK_BATTLE_RETRY_X + 36, CHICK_BATTLE_RETRY_Y + 14,
                      b->mode == CHICK_BATTLE_MODE_VICTORY ? "再来一局" : "重试", 0xFFFF);
        }
        view->hud_hash = hud_hash;
    }

    if (full_frame) {
        lv_obj_invalidate(view->image);
    } else {
        lv_area_t area = { 0, PLAY_Y0, CHICK_BATTLE_W - 1, PLAY_Y1 - 1 };
        lv_obj_invalidate_area(view->image, &area);
        if (hud_dirty) {
            lv_area_t top = { 0, HUD_TOP_Y0, CHICK_BATTLE_W - 1, HUD_TOP_Y1 - 1 };
            lv_area_t bot = { 0, HUD_BOT_Y0, CHICK_BATTLE_W - 1, HUD_BOT_Y1 - 1 };
            lv_obj_invalidate_area(view->image, &top);
            lv_obj_invalidate_area(view->image, &bot);
        }
    }
}
