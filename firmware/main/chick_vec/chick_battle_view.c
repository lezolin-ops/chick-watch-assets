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

static uint16_t blend565(uint16_t dst, uint16_t src, uint8_t a)
{
    if (a >= 250) return src;
    if (a == 0) return dst;
    uint32_t sr = (src >> 11) & 31, sg = (src >> 5) & 63, sb = src & 31;
    uint32_t dr = (dst >> 11) & 31, dg = (dst >> 5) & 63, db = dst & 31;
    uint32_t r = (sr * a + dr * (255 - a)) / 255;
    uint32_t g = (sg * a + dg * (255 - a)) / 255;
    uint32_t b = (sb * a + db * (255 - a)) / 255;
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

static void blit_sheet(uint16_t *fb, const chick_battle_sheet_t *sheet, int frame,
                       int dx, int dy, int dw, int dh, bool flash)
{
    if (!sheet || dw <= 0 || dh <= 0) return;
    for (int y = 0; y < dh; ++y) {
        int sy = y * sheet->cell_h / dh;
        for (int x = 0; x < dw; ++x) {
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
    lv_obj_set_clickable(view->layer, true);
    lv_obj_set_hidden(view->layer, true);
    view->image = lv_image_create(view->layer);
    lv_obj_set_pos(view->image, 0, 0);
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
    if (!chick_battle_assets_load(&view->assets, &view->pack)) return false;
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
    view->visible = true;
    return true;
}

void chick_battle_view_hide(chick_battle_view_t *view)
{
    if (!view) return;
    if (view->layer) lv_obj_set_hidden(view->layer, true);
    chick_battle_assets_free(&view->assets);
    if (view->fb) {
        battle_free(view->fb);
        view->fb = NULL;
    }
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

    const chick_battle_sheet_t *bg = &view->assets.sheets[CHICK_BATTLE_SHEET_BG];
    const chick_battle_sheet_t *sun = &view->assets.sheets[CHICK_BATTLE_SHEET_SUNBEAMS];
    for (int y = 0; y < CHICK_BATTLE_H; ++y) {
        for (int x = 0; x < CHICK_BATTLE_W; ++x) {
            uint16_t c = 0;
            uint8_t a = 255;
            chick_battle_sheet_sample(bg, 0, x, y, &c, &a);
            fb[y * CHICK_BATTLE_W + x] = c;
            uint16_t sc;
            uint8_t sa;
            if (chick_battle_sheet_sample(sun, 0, x, y, &sc, &sa))
                fb[y * CHICK_BATTLE_W + x] = blend565(c, sc, sa);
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
    blit_sheet(fb, &view->assets.sheets[chick_sheet], chick_frame,
               b->chick_x - chick_draw / 2 + shake_x, b->chick_y - chick_draw + 28 + shake_y,
               chick_draw, chick_draw, b->flash_ms > 40 && b->chick_pose == 3);
    blit_sheet(fb, &view->assets.sheets[beetle_sheet], beetle_frame,
               b->beetle_x - beetle_draw / 2 + shake_x, b->beetle_y - beetle_draw + 36 + shake_y,
               beetle_draw, beetle_draw, b->flash_ms > 0);

    if (b->boulder_live) {
        blit_sheet(fb, &view->assets.sheets[CHICK_BATTLE_SHEET_BEETLE_ROLL],
                   anim_frame(b->now_ms, 4, 50),
                   b->boulder_x - 40, 292, 80, 80, false);
    }
    if (b->vfx_ms) {
        int vf = anim_frame(b->now_ms, 4, 40);
        int sid = b->vfx_kind == 2 ? CHICK_BATTLE_SHEET_VFX_PARRY : CHICK_BATTLE_SHEET_VFX_SLASH;
        blit_sheet(fb, &view->assets.sheets[sid], vf, 150, 250, 120, 120, false);
    }
    if (b->unblockable && (b->mode == CHICK_BATTLE_MODE_TELL || b->mode == CHICK_BATTLE_MODE_RING)) {
        fill_rect(fb, 70, 330, 270, 10, 0xC986, 180);
        draw_text(fb, 188, 300, "危", 0xF800);
    }
    if (b->mode == CHICK_BATTLE_MODE_RING && b->ring_dur) {
        int p = (int)b->ring_ms * 100 / (int)b->ring_dur;
        if (p > 100) p = 100;
        int r = 42 - p * 22 / 100;
        uint16_t col = b->unblockable ? 0xF800 : 0xFFE0;
        for (int a = 0; a < 360; a += 8) {
            /* cheap ring dots */
            int cx = 176, cy = 308;
            int dx = (a < 90 || a >= 270) ? r - (a % 90) * r / 90 : -r + (a % 90) * r / 90;
            int dy = (a < 180) ? -r + (a % 90) * r / 45 : r - (a % 90) * r / 45;
            (void)dx; (void)dy;
            put_px(fb, cx + ((a / 8) % 2 ? r : -r) / 2, cy, col, 200);
        }
        fill_rect(fb, 150, 300, 52, 4, col, 220);
    }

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

    fill_round(fb, CHICK_BATTLE_BACK_X, CHICK_BATTLE_BACK_Y, CHICK_BATTLE_BACK_W, CHICK_BATTLE_BACK_H, 10, 0x2124);
    draw_text(fb, CHICK_BATTLE_BACK_X + 10, CHICK_BATTLE_BACK_Y + 10, "返回", 0xFFF6);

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
    if (b->mode == CHICK_BATTLE_MODE_VICTORY || b->mode == CHICK_BATTLE_MODE_DEFEAT) {
        fill_round(fb, CHICK_BATTLE_RETRY_X, CHICK_BATTLE_RETRY_Y, CHICK_BATTLE_RETRY_W, CHICK_BATTLE_RETRY_H, 12, 0x3A08);
        draw_text(fb, CHICK_BATTLE_RETRY_X + 36, CHICK_BATTLE_RETRY_Y + 14,
                  b->mode == CHICK_BATTLE_MODE_VICTORY ? "再来一局" : "重试", 0xFFFF);
    }

    lv_obj_invalidate(view->image);
}
