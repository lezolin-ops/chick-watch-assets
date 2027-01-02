#include "watch_settings.h"
#include "watch_wifi.h"
#include "watch_weather.h"
#include "watch_clock.h"
#include "watch_home_clock.h"
#include "watch_power.h"
#include "watch_audio.h"
#include "chick_vec/chick_scene.h"
#include "chick_vec/chick_wardrobe.h"
#include "chick_vec/chick_battle_runtime.h"
#include "lvgl.h"
#include "driver/gpio.h"
#include "bsp/display.h"
#include "nvs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
static void *wd_ui_alloc(size_t sz) { return heap_caps_malloc(sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
static void  wd_ui_free(void *p) { heap_caps_free(p); }
#else
static void *wd_ui_alloc(size_t sz) { return malloc(sz); }
static void  wd_ui_free(void *p) { free(p); }
#endif
LV_FONT_DECLARE(watch_font_24);
LV_FONT_DECLARE(chick_battle_settings_font);
enum { HOME, NETWORK, WEATHER, WEATHER_CITY, WEATHER_SEARCH, PASSWORD, RESULT, BRIGHTNESS, SOUND, UPDATE, WARDROBE };
static lv_obj_t *s_screen, *s_content, *s_title, *s_back_btn, *s_password, *s_keyboard, *s_value;
static uint8_t s_wd_tab; /* 0=毛色, 1=头饰, 2=颈饰 */
static uint8_t *s_wd_icon_buf[8];
static lv_image_dsc_t s_wd_icon_dsc[8];
static bool s_wd_icon_ok[8];
static lv_timer_t *s_timer;
static int s_page;
static bool s_active, s_ready, s_waiting;
static bool s_blanked, s_boot_pressed, s_boot_burst;
static uint32_t s_boot_edge, s_boot_burst_until;
static unsigned s_brightness = 50, s_revision;
static uint32_t s_weather_rev, s_weather_search_rev;
static bool s_search_results_mode;
static char s_search_draft[36];
static bool s_home_clock_enabled = true;
static bool s_home_clock_save_failed;
static bool s_offline_save_failed;
static bool s_wifi_toggle_failed;
static bool s_audio_save_failed;
static bool s_audio_vol_save_failed;
static wifi_ap_record_t s_selected;
static watch_wifi_status_t s_status;
static watch_weather_snapshot_t s_weather;
/* Official LVGL keyboard_2 pattern, enlarged four-row password maps. */
static const char *const lower_map[] = {"q","w","e","r","t","y","u","i","o","p","\n",
    "a","s","d","f","g","h","j","k","l","\n",
    "ABC","z","x","c","v","b","n","m",LV_SYMBOL_BACKSPACE,"\n","1#"," ",LV_SYMBOL_OK,""};
static const char *const upper_map[] = {"Q","W","E","R","T","Y","U","I","O","P","\n",
    "A","S","D","F","G","H","J","K","L","\n",
    "abc","Z","X","C","V","B","N","M",LV_SYMBOL_BACKSPACE,"\n","1#"," ",LV_SYMBOL_OK,""};
static const char *const special_map[] = {"1","2","3","4","5","6","7","8","9","0","\n",
    "!","@","#","$","%","^","&","*","(",")","\n",
    "-","_","=","+","/","?",".",",",":",LV_SYMBOL_BACKSPACE,"\n","abc"," ",LV_SYMBOL_OK,""};
static const char *const extra_map[] = {"[","]","{","}","<",">","\\","|","~","`","\n",
    "\"","'",";","!","@","#","$","%","&","*","\n",
    "-","_","=","+","/","?",".",",",":",LV_SYMBOL_BACKSPACE,"\n","abc"," ",LV_SYMBOL_OK,""};
static lv_buttonmatrix_ctrl_t letter_ctrl[31], symbol_ctrl[33];
static void wd_ui_release_icons(void)
{
    for(unsigned i = 0; i < 8; i++) {
        if(s_wd_icon_buf[i]) { wd_ui_free(s_wd_icon_buf[i]); s_wd_icon_buf[i] = NULL; }
        s_wd_icon_ok[i] = false;
    }
}
static const lv_image_dsc_t *wd_ui_get_icon(uint8_t slot, uint8_t item_id)
{
    if(slot > 1 || item_id < 1 || item_id > 4) return NULL;
    unsigned idx = (unsigned)slot * 4u + (unsigned)(item_id - 1u);
    if(!s_wd_icon_ok[idx]) {
        if(!s_wd_icon_buf[idx]) s_wd_icon_buf[idx] = (uint8_t *)wd_ui_alloc(64u * 64u * 3u);
        if(s_wd_icon_buf[idx]) {
            s_wd_icon_ok[idx] = chick_wd_decode_icon(slot, item_id, s_wd_icon_buf[idx],
                                                     64u * 64u * 3u, &s_wd_icon_dsc[idx]);
        }
    }
    return s_wd_icon_ok[idx] ? &s_wd_icon_dsc[idx] : NULL;
}
static void apply_screen_theme(bool warm)
{
    lv_obj_set_style_bg_color(s_screen, lv_color_hex(warm ? 0xFFF8EC : 0x090B0B), 0);
    lv_obj_set_style_text_color(s_screen, lv_color_hex(warm ? 0x4A331C : 0xF3F5F2), 0);
    lv_obj_set_style_text_color(s_title, lv_color_hex(warm ? 0x4A331C : 0xF3F5F2), 0);
    if(s_back_btn) {
        lv_obj_set_style_bg_color(s_back_btn, lv_color_hex(warm ? 0xF2E4CE : 0x252B24), 0);
        lv_obj_set_style_text_color(s_back_btn, lv_color_hex(warm ? 0x5C4328 : 0xF3F5F2), 0);
    }
}
static void page(int next);
static lv_obj_t *label(lv_obj_t *parent, const char *text, int x, int y, int width)
{
    lv_obj_t *obj = lv_label_create(parent); lv_label_set_text(obj, text);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xF3F5F2), 0);
    lv_obj_set_style_text_font(obj, &watch_font_24, 0);
    lv_obj_set_pos(obj, x, y); lv_obj_set_width(obj, width);
    return obj;
}
static void action(lv_event_t *event);
static lv_obj_t *button(lv_obj_t *parent, const char *text, int x, int y, int w, int h, int code)
{
    lv_obj_t *obj = lv_button_create(parent);
    lv_obj_set_pos(obj, x, y); lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(0x252B24), 0);
    lv_obj_set_style_shadow_width(obj, 0, 0); lv_obj_set_style_radius(obj, 16, 0);
    if(code == 10 || code == 11 || code == 19 || code == 20 || code == 23 || (s_page == RESULT && code == HOME)) {
        lv_obj_set_style_bg_color(obj, lv_color_hex(0xB5CF83), 0);
        lv_obj_set_style_text_color(obj, lv_color_hex(0x182111), 0);
    }
    lv_obj_t *caption = lv_label_create(obj); lv_label_set_text(caption, text);
    lv_obj_set_width(caption, w - 24); lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(caption);
    lv_obj_add_event_cb(obj, action, LV_EVENT_CLICKED, (void *)(intptr_t)code);
    return obj;
}
static lv_obj_t *home_row(lv_obj_t *parent, const char *title, const char *detail, int y, int code)
{
    lv_obj_t *row = button(parent, "", 8, y, 346, 62, code);
    lv_obj_set_style_pad_all(row, 0, 0); lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_scrollable(row, false);
    lv_obj_t *name = label(row, title, 20, 4, 220);
    lv_obj_t *state = label(row, detail, 20, 32, 220);
    lv_label_set_long_mode(state, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(state, 28);
    lv_obj_set_clickable(name, false); lv_obj_set_clickable(state, false);
    lv_obj_set_style_text_color(state, lv_color_hex(0xA9B0A4), 0);
    lv_obj_t *arrow = label(row, LV_SYMBOL_RIGHT, 304, 18, 24);
    lv_obj_set_clickable(arrow, false);
    return row;
}
static void submit_city_search(void)
{
    const char *text = s_password ? lv_textarea_get_text(s_password) : s_search_draft;
    snprintf(s_search_draft, sizeof(s_search_draft), "%s", text ? text : "");
    size_t len = strlen(s_search_draft);
    while(len > 0 && s_search_draft[len - 1] == ' ') s_search_draft[--len] = '\0';
    const char *trimmed = s_search_draft;
    while(*trimmed == ' ') trimmed++;
    if(strlen(trimmed) < 2) {
        lv_label_set_text(s_title, "至少2个字符");
        return;
    }
    s_search_results_mode = true;
    watch_weather_request_search(trimmed);
    page(WEATHER_SEARCH);
}
static void connect_selected(void)
{
    const char *password = s_password ? lv_textarea_get_text(s_password) : "";
    if(s_selected.authmode != WIFI_AUTH_OPEN && strlen(password) < 8) {
        lv_label_set_text(s_title, "密码至少8位"); return;
    }
    esp_err_t err = watch_wifi_connect(&s_selected, password);
    if(err != ESP_OK) {
        lv_label_set_text(s_title, "网络忙，请稍后重试");
        return;
    }
    s_waiting = true; page(RESULT);
}
static void keyboard_event(lv_event_t *e)
{
    if(lv_event_get_code(e) == LV_EVENT_READY) {
        if(s_page == WEATHER_SEARCH) submit_city_search();
        else connect_selected();
    } else if(lv_event_get_code(e) == LV_EVENT_CANCEL) {
        page(s_page == WEATHER_SEARCH ? WEATHER_CITY : NETWORK);
    }
}
static void brightness_event(lv_event_t *e)
{
    s_brightness = lv_slider_get_value(lv_event_get_target_obj(e));
    char value[16]; snprintf(value, sizeof(value), "%u%%", s_brightness);
    lv_label_set_text(s_value, value); bsp_display_brightness_set(s_brightness);
    if(lv_event_get_code(e) == LV_EVENT_RELEASED) {
        nvs_handle_t nvs;
        if(nvs_open("pet_display", NVS_READWRITE, &nvs) == ESP_OK) {
            nvs_set_u8(nvs, "brightness", s_brightness); nvs_commit(nvs); nvs_close(nvs);
        }
    }
}
static void volume_event(lv_event_t *e)
{
    uint8_t vol = (uint8_t)lv_slider_get_value(lv_event_get_target_obj(e));
    char value[24]; snprintf(value, sizeof(value), "音量  %u%%", (unsigned)vol);
    if(s_value) lv_label_set_text(s_value, value);
    if(lv_event_get_code(e) == LV_EVENT_RELEASED) {
        s_audio_vol_save_failed = watch_audio_set_volume(vol, true) != ESP_OK;
        if(s_audio_vol_save_failed) page(SOUND);
        else watch_audio_play_preview();
    } else {
        watch_audio_set_volume(vol, false);
    }
}
static void action(lv_event_t *event)
{
    int code = (intptr_t)lv_event_get_user_data(event);
    if(code == 500) {
        watch_settings_exit();
        chick_battle_request_start();
    } else if(code == 400) {
        page(WARDROBE);
    } else if(code >= 410 && code <= 412) {
        s_wd_tab = (uint8_t)(code - 410);
        page(WARDROBE);
    } else if(code >= 420 && code <= 424) {
        uint8_t fur = 0, hat = 0, neck = 0;
        chick_scene_get_wardrobe(&fur, &hat, &neck);
        uint8_t sel = (uint8_t)(code - 420);
        if(s_wd_tab == 0 && sel < CHICK_FUR_COUNT) fur = sel;
        else if(s_wd_tab == 1 && sel < CHICK_HAT_COUNT) hat = sel;
        else if(s_wd_tab == 2 && sel < CHICK_NECK_COUNT) neck = sel;
        chick_scene_set_wardrobe(fur, hat, neck);
        page(WARDROBE);
    } else if(code == 430) {
        watch_settings_exit();
    } else if(code >= 300) {
        unsigned index = (unsigned)(code - 300);
        if(index >= s_weather.search_count) return;
        if(watch_weather_set_city(&s_weather.search_results[index]) == ESP_OK) page(WEATHER);
        else page(WEATHER_SEARCH);
    } else if(code >= 200) {
        const watch_weather_city_t *city = watch_weather_preset_at((unsigned)(code - 200));
        if(!city) return;
        if(watch_weather_set_city(city) == ESP_OK) page(WEATHER);
        else page(WEATHER_CITY);
    } else if(code >= 100) {
        if(s_waiting || s_status.state == WATCH_WIFI_SCANNING || s_status.state == WATCH_WIFI_CONNECTING) return;
        unsigned index = code - 100;
        if(index >= s_status.count) return;
        s_selected = s_status.aps[index];
        if(s_selected.authmode == WIFI_AUTH_OPEN) connect_selected(); else page(PASSWORD);
    } else if(code == 10) {
        if(watch_wifi_scan() == ESP_OK) { s_waiting = true; page(NETWORK); }
    } else if(code == 11) connect_selected();
    else if(code == 12 && s_password) lv_textarea_set_password_mode(s_password, !lv_textarea_get_password_mode(s_password));
    else if(code == 13) watch_settings_back();
    else if(code == 14 && s_keyboard) lv_keyboard_set_mode(s_keyboard, LV_KEYBOARD_MODE_USER_1);
    else if(code == 20) {
        watch_weather_request_refresh();
        page(WEATHER);
    } else if(code == 21) {
        page(WEATHER_CITY);
    } else if(code == 22) {
        s_search_results_mode = false;
        s_search_draft[0] = '\0';
        page(WEATHER_SEARCH);
    } else if(code == 23) {
        submit_city_search();
    } else if(code == 24) {
        s_search_results_mode = false;
        page(WEATHER_SEARCH);
    } else if(code == 15) {
        s_wifi_toggle_failed=watch_wifi_set_enabled(!s_status.enabled)!=ESP_OK;
        if(!s_wifi_toggle_failed)s_waiting=false;
        page(NETWORK);
    }
    else if(code == 17) {
        s_offline_save_failed=watch_wifi_set_offline_auto_off(!s_status.offline_auto_off)!=ESP_OK;
        page(NETWORK);
    }
    else if(code == 18) {
        bool next = !watch_audio_is_enabled();
        s_audio_save_failed = watch_audio_set_enabled(next) != ESP_OK;
        s_audio_vol_save_failed = false;
        page(SOUND);
        if(!s_audio_save_failed && next) watch_audio_play_preview();
    }
    else if(code == 19) {
        watch_audio_play_preview();
    }
    else if(code == 16) {
        bool next = !s_home_clock_enabled;
        nvs_handle_t nvs;
        esp_err_t err = nvs_open("pet_display", NVS_READWRITE, &nvs);
        if(err == ESP_OK) {
            err = nvs_set_u8(nvs, "home_clock", next);
            if(err == ESP_OK) err = nvs_commit(nvs);
            nvs_close(nvs);
        }
        s_home_clock_save_failed = err != ESP_OK;
        if(!s_home_clock_save_failed) {
            s_home_clock_enabled = next;
            watch_home_clock_set_enabled(next);
        }
        page(HOME);
    }
    else if(code == NETWORK) {
        if(!s_ready) { page(RESULT); return; }
        if(watch_wifi_scan() == ESP_OK) s_waiting = true;
        page(NETWORK);
    } else page(code);
}
static void network_switch_row(const char *name,const char *state_text,int y,bool enabled,int code)
{
    lv_obj_t *row=button(s_content,"",8,y,346,68,code);
    lv_obj_set_style_pad_all(row,0,0);lv_obj_set_style_border_width(row,0,0);
    lv_obj_set_scrollable(row,false);
    lv_obj_t *name_label=label(row,name,20,8,220);lv_obj_set_clickable(name_label,false);
    lv_obj_t *state_label=label(row,state_text,20,38,220);lv_obj_set_clickable(state_label,false);
    lv_obj_set_style_text_color(state_label,lv_color_hex(0xA9B0A4),0);
    lv_obj_t *toggle=lv_switch_create(row);
    lv_obj_set_pos(toggle,254,10);lv_obj_set_size(toggle,76,48);
    lv_obj_set_style_bg_color(toggle,lv_color_hex(0xB5CF83),LV_PART_INDICATOR|LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(toggle,lv_color_hex(0x182111),LV_PART_KNOB);
    if(enabled)lv_obj_add_state(toggle,LV_STATE_CHECKED);
    lv_obj_add_event_cb(toggle,action,LV_EVENT_VALUE_CHANGED,(void *)(intptr_t)code);
}
static lv_obj_t *card_box(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_set_pos(box, x, y); lv_obj_set_size(box, w, h);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x161B16), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_radius(box, 16, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_scrollable(box, false);
    return box;
}
static lv_obj_t *create_qwerty_keyboard(lv_obj_t *textarea)
{
    lv_obj_t *kb = lv_keyboard_create(s_screen);
    lv_obj_set_align(kb, LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(kb, 24, 210); lv_obj_set_size(kb, 362, 230);
    lv_obj_set_style_text_font(kb, &lv_font_montserrat_24, 0);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x090B0B), 0);
    lv_obj_set_style_bg_color(kb, lv_color_hex(0x252B24), LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, lv_color_hex(0xF3F5F2), LV_PART_ITEMS);
    lv_obj_set_style_pad_row(kb, 8, 0); lv_obj_set_style_pad_column(kb, 4, 0);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_LOWER, lower_map, letter_ctrl);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_TEXT_UPPER, upper_map, letter_ctrl);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_SPECIAL, special_map, symbol_ctrl);
    lv_keyboard_set_map(kb, LV_KEYBOARD_MODE_USER_1, extra_map, symbol_ctrl);
    lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_TEXT_LOWER);
    lv_keyboard_set_popovers(kb, true); lv_keyboard_set_textarea(kb, textarea);
    lv_obj_add_event_cb(kb, keyboard_event, LV_EVENT_ALL, NULL);
    lv_obj_t *space = label(kb, "空格", 0, 0, 72);
    lv_obj_set_style_text_align(space, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(space, LV_ALIGN_BOTTOM_MID, 0, -16);
    lv_obj_set_clickable(space, false);
    return kb;
}
static void page(int next)
{
    s_page = next;
    if(s_keyboard) lv_obj_delete(s_keyboard);
    s_password = s_keyboard = NULL;
    lv_obj_clean(s_content);
    watch_wifi_status(&s_status); s_revision = s_status.revision;
    watch_weather_snapshot(&s_weather);
    s_weather_rev = s_weather.revision;
    s_weather_search_rev = s_weather.search_revision;
    const char *titles[] = {"设置", "Wi-Fi", "天气", "切换城市", "搜索城市", "输入密码", "连接 Wi-Fi", "屏幕亮度", "音效", "系统更新", "小鸡衣橱"};
    lv_label_set_text(s_title, titles[next]);
    apply_screen_theme(next == WARDROBE);
    if(next != WARDROBE) wd_ui_release_icons();
    if(next == HOME) {
        lv_obj_t *list = lv_obj_create(s_content);
        lv_obj_set_pos(list, 0, 0); lv_obj_set_size(list, 362, 336);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_pad_all(list, 0, 0); lv_obj_set_scroll_dir(list, LV_DIR_VER);

        home_row(list, "网络", s_status.state == WATCH_WIFI_CONNECTED ? "已连接" : s_status.enabled ? "未连接" : "已关闭", 2, NETWORK);
        char wdetail[80];
        if(s_weather.has_data && !s_weather.stale) {
            char tstr[16]; watch_weather_format_temp_whole(s_weather.data.temp_c10, tstr, sizeof(tstr));
            snprintf(wdetail, sizeof(wdetail), "%s %s %s", s_weather.city.name, tstr,
                     watch_weather_wmo_label(s_weather.data.wmo_code));
        } else if(s_weather.has_data && s_weather.stale) {
            snprintf(wdetail, sizeof(wdetail), "%s 已过期", s_weather.city.name);
        } else {
            snprintf(wdetail, sizeof(wdetail), "%s 未更新", s_weather.city.name);
        }
        home_row(list, "天气", wdetail, 70, WEATHER);
        char text[48]; snprintf(text, sizeof(text), "当前 %u%%", s_brightness);
        home_row(list, "屏幕亮度", text, 138, BRIGHTNESS);
        lv_obj_t *row = button(list, "", 8, 206, 346, 62, 16);
        lv_obj_set_style_pad_all(row, 0, 0); lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_scrollable(row, false);
        lv_obj_t *name = label(row, "桌面时钟", 20, 4, 210);
        lv_obj_set_clickable(name, false);
        lv_obj_t *state = label(row, s_home_clock_save_failed ? "未保存，请重试" :
            s_home_clock_enabled ? "已开启" : "已关闭", 20, 32, 210);
        lv_label_set_long_mode(state, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(state, 28);
        lv_obj_set_clickable(state, false);
        lv_obj_set_style_text_color(state, lv_color_hex(0xA9B0A4), 0);
        lv_obj_t *toggle = lv_switch_create(row);
        lv_obj_set_pos(toggle, 254, 7); lv_obj_set_size(toggle, 76, 48);
        lv_obj_set_style_bg_color(toggle, lv_color_hex(0xB5CF83), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(toggle, lv_color_hex(0x182111), LV_PART_KNOB);
        if(s_home_clock_enabled) lv_obj_add_state(toggle, LV_STATE_CHECKED);
        lv_obj_add_event_cb(toggle, action, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)16);
        char adetail[32];
        if(watch_audio_is_enabled()) snprintf(adetail, sizeof(adetail), "已开启 · %u%%", (unsigned)watch_audio_get_volume());
        else snprintf(adetail, sizeof(adetail), "已静音");
        home_row(list, "音效", adetail, 274, SOUND);
        uint8_t wfur = 0, what = 0, wneck = 0;
        chick_scene_get_wardrobe(&wfur, &what, &wneck);
        char wddetail[64];
        if(!what && !wneck) snprintf(wddetail, sizeof(wddetail), "%s", chick_wd_fur_name(wfur));
        else if(what && wneck) snprintf(wddetail, sizeof(wddetail), "%s · %s", chick_wd_hat_name(what), chick_wd_neck_name(wneck));
        else snprintf(wddetail, sizeof(wddetail), "%s", what ? chick_wd_hat_name(what) : chick_wd_neck_name(wneck));
        home_row(list, "小鸡衣橱", wddetail, 342, 400);
        home_row(list, "系统更新", "功能待接入", 410, UPDATE);
        {
            lv_obj_t *brow = home_row(list, "对战", "岩石甲虫试玩", 478, 500);
            for(uint32_t i = 0; i < lv_obj_get_child_count(brow); i++) {
                lv_obj_t *ch = lv_obj_get_child(brow, i);
                if(lv_obj_check_type(ch, &lv_label_class))
                    lv_obj_set_style_text_font(ch, &chick_battle_settings_font, 0);
            }
        }
        lv_obj_t *hint = label(s_content, "按 BOOT 返回", 66, 342, 230);
        lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
    } else if(next == WEATHER) {
        lv_obj_t *hero = card_box(s_content, 8, 4, 346, 128);
        lv_obj_t *city_lbl = label(hero, s_weather.city.name, 16, 8, 206);
        lv_label_set_long_mode(city_lbl, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(city_lbl, 30);

        char tag[24];
        uint32_t tag_color = 0xA9B0A4;
        if(s_weather.state == WATCH_WEATHER_UPDATING) {
            snprintf(tag, sizeof(tag), "更新中…");
            tag_color = 0xB5CF83;
        } else if(s_weather.has_data && s_weather.stale) {
            snprintf(tag, sizeof(tag), "已过期");
            tag_color = 0xE8B546;
        } else if(s_weather.has_data && strlen(s_weather.data.observed_at) >= 16) {
            snprintf(tag, sizeof(tag), "%.5s", s_weather.data.observed_at + 11);
        } else {
            snprintf(tag, sizeof(tag), "未更新");
        }
        lv_obj_t *tag_lbl = label(hero, tag, 224, 8, 108);
        lv_obj_set_style_text_align(tag_lbl, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_style_text_color(tag_lbl, lv_color_hex(tag_color), 0);

        char tmain[16] = "--°C";
        if(s_weather.has_data) watch_weather_format_temp_whole(s_weather.data.temp_c10, tmain, sizeof(tmain));
        lv_obj_t *temp_lbl = lv_label_create(hero);
        lv_label_set_text(temp_lbl, tmain);
        lv_obj_set_style_text_font(temp_lbl, &lv_font_montserrat_48, 0);
        lv_obj_set_style_text_color(temp_lbl, lv_color_hex(0xFFFDF5), 0);
        lv_obj_set_pos(temp_lbl, 16, 40); lv_obj_set_width(temp_lbl, 168);

        lv_obj_t *cond_lbl = label(hero, s_weather.has_data ? watch_weather_wmo_label(s_weather.data.wmo_code) : "--",
                                   186, 40, 146);
        lv_obj_set_style_text_align(cond_lbl, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_style_text_color(cond_lbl, lv_color_hex(0xB5CF83), 0);

        char hum[24] = "";
        if(s_weather.has_data) snprintf(hum, sizeof(hum), "湿度 %u%%", (unsigned)s_weather.data.humidity);
        lv_obj_t *hum_lbl = label(hero, hum, 186, 68, 146);
        lv_obj_set_style_text_align(hum_lbl, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_set_style_text_color(hum_lbl, lv_color_hex(0xA9B0A4), 0);

        char status_line[96];
        uint32_t status_color = 0xA9B0A4;
        if(s_weather.state == WATCH_WEATHER_UPDATING) {
            snprintf(status_line, sizeof(status_line), "正在更新天气…");
            status_color = 0xB5CF83;
        } else if(s_weather.state == WATCH_WEATHER_FAILED) {
            snprintf(status_line, sizeof(status_line), "%s", s_weather.message);
            status_color = 0xE8B546;
        } else if(s_weather.has_data && s_weather.stale) {
            snprintf(status_line, sizeof(status_line), "数据已过期，请刷新");
            status_color = 0xE8B546;
        } else if(s_weather.has_data && s_weather.data.day_count > 0) {
            snprintf(status_line, sizeof(status_line), "数据来源 Open-Meteo");
        } else {
            snprintf(status_line, sizeof(status_line), "%s",
                     !s_status.enabled ? "Wi-Fi 已关闭" : s_weather.message);
        }
        lv_obj_t *st_lbl = label(hero, status_line, 16, 98, 314);
        lv_label_set_long_mode(st_lbl, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(st_lbl, 28);
        lv_obj_set_style_text_color(st_lbl, lv_color_hex(status_color), 0);

        lv_obj_t *fc = card_box(s_content, 8, 140, 346, 144);
        if(s_weather.has_data && s_weather.data.day_count > 0) {
            static const char *const k_day_names[3] = {"今天", "明天", "后天"};
            for(unsigned i = 0; i < s_weather.data.day_count && i < 3; i++) {
                int ry = 12 + (int)i * 42;
                label(fc, k_day_names[i], 16, ry, 76);
                lv_obj_t *dc = label(fc, watch_weather_wmo_label(s_weather.data.days[i].wmo_code), 96, ry, 108);
                lv_label_set_long_mode(dc, LV_LABEL_LONG_MODE_DOTS);
                lv_obj_set_height(dc, 30);
                lv_obj_set_style_text_color(dc, lv_color_hex(0xB5CF83), 0);
                char rng[24];
                watch_weather_format_range(s_weather.data.days[i].temp_min_c10,
                                           s_weather.data.days[i].temp_max_c10, rng, sizeof(rng));
                lv_obj_t *dr = label(fc, rng, 206, ry, 124);
                lv_obj_set_style_text_align(dr, LV_TEXT_ALIGN_RIGHT, 0);
            }
        } else {
            lv_obj_t *empty = label(fc, !s_status.enabled ? "Wi-Fi 已关闭\n请先在网络中开启" :
                                    "暂无天气数据\n联网后点击刷新", 16, 40, 314);
            lv_obj_set_style_text_align(empty, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_set_style_text_color(empty, lv_color_hex(0xA9B0A4), 0);
        }

        lv_obj_t *refresh_btn = button(s_content,
            s_weather.state == WATCH_WEATHER_UPDATING ? "更新中…" : "刷新", 8, 294, 166, 56, 20);
        if(s_weather.state == WATCH_WEATHER_UPDATING || !s_status.enabled)
            lv_obj_add_state(refresh_btn, LV_STATE_DISABLED);
        button(s_content, "切换城市", 188, 294, 166, 56, 21);
    } else if(next == WEATHER_CITY) {
        button(s_content, "搜索其他城市…", 8, 0, 346, 54, 22);
        char cur_line[80];
        if(s_weather.city_save_failed) snprintf(cur_line, sizeof(cur_line), "保存失败，请重试");
        else snprintf(cur_line, sizeof(cur_line), "当前：%s", s_weather.city.name);
        lv_obj_t *cur = label(s_content, cur_line, 8, 60, 346);
        lv_label_set_long_mode(cur, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(cur, 30);
        lv_obj_set_style_text_color(cur, lv_color_hex(s_weather.city_save_failed ? 0xE8B546 : 0xA9B0A4), 0);

        lv_obj_t *list = lv_obj_create(s_content);
        lv_obj_set_pos(list, 0, 96); lv_obj_set_size(list, 362, 256);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_pad_all(list, 0, 0); lv_obj_set_scroll_dir(list, LV_DIR_VER);
        unsigned n = watch_weather_preset_count();
        for(unsigned i = 0; i < n; i++) {
            const watch_weather_city_t *c = watch_weather_preset_at(i);
            bool active = (c->lat_e4 == s_weather.city.lat_e4 && c->lon_e4 == s_weather.city.lon_e4 &&
                           strcmp(c->name, s_weather.city.name) == 0);
            char item[72];
            snprintf(item, sizeof(item), "%s%s  %s", active ? LV_SYMBOL_OK " " : "", c->name, c->region);
            lv_obj_t *b = button(list, item, 8, (int)i * 66, 346, 58, 200 + (int)i);
            if(active) {
                lv_obj_set_style_bg_color(b, lv_color_hex(0xB5CF83), 0);
                lv_obj_set_style_text_color(b, lv_color_hex(0x182111), 0);
            }
        }
    } else if(next == WEATHER_SEARCH) {
        s_password = lv_textarea_create(s_content);
        lv_obj_set_pos(s_password, 4, 6); lv_obj_set_size(s_password, 292, 54);
        lv_textarea_set_one_line(s_password, true);
        lv_textarea_set_max_length(s_password, 32);
        lv_textarea_set_placeholder_text(s_password, "城市拼音或英文");
        if(s_search_draft[0]) lv_textarea_set_text(s_password, s_search_draft);
        lv_obj_set_style_bg_color(s_password, lv_color_hex(0x252B24), 0);
        lv_obj_set_style_text_color(s_password, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
        lv_obj_set_style_text_color(s_password, lv_color_hex(0xFFFFFF), LV_PART_CURSOR);
        lv_obj_set_style_text_color(s_password, lv_color_hex(0xA9B0A4), LV_PART_TEXTAREA_PLACEHOLDER);
        lv_obj_set_style_border_color(s_password, lv_color_hex(0x4C5548), 0);
        if(s_search_results_mode) {
            lv_obj_add_event_cb(s_password, action, LV_EVENT_CLICKED, (void *)(intptr_t)24);
        }
        button(s_content, LV_SYMBOL_OK, 304, 6, 54, 54, 23);

        if(!s_search_results_mode) {
            lv_obj_t *hint = label(s_content, "输入拼音或英文，如 Shanghai", 8, 68, 346);
            lv_obj_set_style_text_color(hint, lv_color_hex(0xA9B0A4), 0);
            s_keyboard = create_qwerty_keyboard(s_password);
        } else {
            const char *msg = s_weather.city_save_failed ? "保存失败，请重试" :
                s_weather.search_message[0] ? s_weather.search_message : "正在搜索城市…";
            lv_obj_t *st = label(s_content, msg, 8, 68, 346);
            lv_label_set_long_mode(st, LV_LABEL_LONG_MODE_DOTS);
            lv_obj_set_height(st, 30);
            lv_obj_set_style_text_color(st, lv_color_hex(
                (s_weather.city_save_failed || s_weather.search_state == WATCH_SEARCH_FAILED) ? 0xE8B546 : 0xA9B0A4), 0);

            lv_obj_t *list = lv_obj_create(s_content);
            lv_obj_set_pos(list, 0, 104); lv_obj_set_size(list, 362, 248);
            lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(list, 0, 0);
            lv_obj_set_style_pad_all(list, 0, 0); lv_obj_set_scroll_dir(list, LV_DIR_VER);
            for(unsigned i = 0; i < s_weather.search_count; i++) {
                char line[104];
                if(s_weather.search_results[i].region[0])
                    snprintf(line, sizeof(line), "%s, %s", s_weather.search_results[i].name, s_weather.search_results[i].region);
                else
                    snprintf(line, sizeof(line), "%s", s_weather.search_results[i].name);
                lv_obj_t *b = button(list, line, 8, (int)i * 66, 346, 58, 300 + (int)i);
                lv_obj_t *cap = lv_obj_get_child(b, 0);
                if(cap) lv_label_set_long_mode(cap, LV_LABEL_LONG_MODE_DOTS);
            }
            if(s_weather.search_state == WATCH_SEARCH_EMPTY || s_weather.search_state == WATCH_SEARCH_FAILED) {
                button(list, "重新输入", 8, 12, 346, 56, 24);
            }
        }
    } else if(next == NETWORK) {
        network_switch_row("Wi-Fi",s_wifi_toggle_failed ? "请重试" : s_status.enabled ? "已开启" : "已关闭",0,s_status.enabled,15);
        network_switch_row("离线15分钟关闭",s_offline_save_failed ? "未保存，请重试" :
            s_status.offline_auto_off ? "已开启" : "已关闭",76,s_status.offline_auto_off,17);
        lv_obj_t *network_status=label(s_content,!s_ready ? "网络初始化失败，请重启" :
            !s_status.enabled ? (s_status.auto_stopped ? "离线超时，已关闭" : "Wi-Fi 已关闭") :
            s_waiting || s_status.state==WATCH_WIFI_SCANNING ? "正在搜索 Wi-Fi…" :
            s_status.state==WATCH_WIFI_FAILED ? s_status.message : "2.4 GHz Wi-Fi",8,148,346);
        lv_label_set_long_mode(network_status,LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(network_status,40);
        lv_obj_t *list = lv_obj_create(s_content);
        lv_obj_set_pos(list, 0, 192); lv_obj_set_size(list, 362, 100);
        lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_pad_all(list, 0, 0); lv_obj_set_scroll_dir(list, LV_DIR_VER);
        for(unsigned i = 0; s_status.enabled && i < s_status.count; i++) {
            char text[96]; snprintf(text, sizeof(text), "%s  %s", s_status.aps[i].ssid,
                s_status.aps[i].authmode == WIFI_AUTH_OPEN ? "" : "*");
            lv_obj_t *b = button(list, text, 8, i * 76, 346, 68, 100 + i);
            if(s_status.aps[i].authmode != WIFI_AUTH_OPEN && s_status.aps[i].authmode != WIFI_AUTH_WPA2_PSK &&
               s_status.aps[i].authmode != WIFI_AUTH_WPA_WPA2_PSK && s_status.aps[i].authmode != WIFI_AUTH_WPA3_PSK &&
               s_status.aps[i].authmode != WIFI_AUTH_WPA2_WPA3_PSK) lv_obj_add_state(b, LV_STATE_DISABLED);
        }
        if(s_status.enabled && !s_status.count && !s_waiting && s_status.state != WATCH_WIFI_SCANNING)
            label(list, "点击刷新列表搜索网络", 8, 16, 340);
        lv_obj_t *refresh = button(s_content, "刷新列表", 8, 292, 346, 56, 10);
        if(!s_status.enabled || s_waiting || s_status.state == WATCH_WIFI_SCANNING || s_status.state == WATCH_WIFI_CONNECTING)
            lv_obj_add_state(refresh, LV_STATE_DISABLED);
    } else if(next == PASSWORD) {
        label(s_content, (const char *)s_selected.ssid, 8, 0, 256);
        button(s_content, "#+=", 272, 0, 90, 36, 14);
        s_password = lv_textarea_create(s_content);
        lv_obj_set_pos(s_password, 4, 42); lv_obj_set_size(s_password, 248, 58);
        lv_textarea_set_one_line(s_password, true); lv_textarea_set_password_mode(s_password, true);
        lv_textarea_set_max_length(s_password, 63); lv_textarea_set_placeholder_text(s_password, "Wi-Fi 密码");
        lv_obj_set_style_bg_color(s_password, lv_color_hex(0x252B24), 0);
        lv_obj_set_style_text_color(s_password, lv_color_hex(0xFFFFFF), LV_PART_MAIN);
        lv_obj_set_style_text_color(s_password, lv_color_hex(0xFFFFFF), LV_PART_CURSOR);
        lv_obj_set_style_text_color(s_password, lv_color_hex(0xA9B0A4), LV_PART_TEXTAREA_PLACEHOLDER);
        lv_obj_set_style_border_color(s_password, lv_color_hex(0x4C5548), 0);
        button(s_content, LV_SYMBOL_EYE_OPEN, 260, 42, 48, 58, 12);
        button(s_content, LV_SYMBOL_OK, 314, 42, 48, 58, 11);
        s_keyboard = create_qwerty_keyboard(s_password);
    } else if(next == RESULT) {
        label(s_content, s_waiting || s_status.state == WATCH_WIFI_CONNECTING ? "正在连接…" :
            !s_ready ? "网络初始化失败，请重启" :
            s_status.state == WATCH_WIFI_CONNECTED ? "已连接" : "连接未成功", 8, 22, 346);
        label(s_content, s_status.ssid, 8, 82, 346);
        label(s_content, s_waiting ? "请稍候" : s_status.message, 8, 134, 346);
        if(s_status.state == WATCH_WIFI_CONNECTED && !s_waiting) label(s_content, s_status.ip, 8, 210, 346);
        button(s_content, s_status.state == WATCH_WIFI_CONNECTED ? "完成" : "返回网络列表", 8, 272, 346, 64,
               s_status.state == WATCH_WIFI_CONNECTED ? HOME : NETWORK);
    } else if(next == BRIGHTNESS) {
        char text[16]; snprintf(text, sizeof(text), "%u%%", s_brightness);
        s_value = label(s_content, text, 8, 30, 346);
        lv_obj_t *slider = lv_slider_create(s_content); lv_obj_set_pos(slider, 20, 120); lv_obj_set_size(slider, 318, 24);
        lv_obj_set_style_bg_color(slider, lv_color_hex(0xB5CF83), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(slider, lv_color_hex(0xB5CF83), LV_PART_KNOB);
        lv_slider_set_range(slider, 10, 100); lv_slider_set_value(slider, s_brightness, LV_ANIM_OFF);
        lv_obj_add_event_cb(slider, brightness_event, LV_EVENT_VALUE_CHANGED, NULL);
        lv_obj_add_event_cb(slider, brightness_event, LV_EVENT_RELEASED, NULL);
        label(s_content, "拖动调节，松手保存\n时钟页保持低亮度", 8, 190, 346);
    } else if(next == SOUND) {
        bool en = watch_audio_is_enabled();
        uint8_t vol = watch_audio_get_volume();
        network_switch_row("互动音效", s_audio_save_failed ? "未保存，请重试" :
            en ? "已开启" : "已静音", 4, en, 18);
        char vtext[32];
        if(en) snprintf(vtext, sizeof(vtext), "音量  %u%%", (unsigned)vol);
        else snprintf(vtext, sizeof(vtext), "音量  已静音");
        s_value = label(s_content, vtext, 8, 88, 346);
        lv_obj_t *slider = lv_slider_create(s_content);
        lv_obj_set_pos(slider, 20, 132); lv_obj_set_size(slider, 318, 24);
        lv_obj_set_style_bg_color(slider, lv_color_hex(0xB5CF83), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(slider, lv_color_hex(0xB5CF83), LV_PART_KNOB);
        lv_slider_set_range(slider, WATCH_AUDIO_MIN_VOLUME, WATCH_AUDIO_MAX_VOLUME);
        lv_slider_set_value(slider, vol, LV_ANIM_OFF);
        if(!en) lv_obj_add_state(slider, LV_STATE_DISABLED);
        lv_obj_add_event_cb(slider, volume_event, LV_EVENT_VALUE_CHANGED, NULL);
        lv_obj_add_event_cb(slider, volume_event, LV_EVENT_RELEASED, NULL);
        lv_obj_t *test_btn = button(s_content, "试听音效", 8, 184, 346, 56, 19);
        if(!en) lv_obj_add_state(test_btn, LV_STATE_DISABLED);
        lv_obj_t *hint = label(s_content, s_audio_vol_save_failed ? "音量未保存，请重试" :
            "仅互动时发声\n夜间自动静音", 8, 258, 346);
        lv_obj_set_style_text_color(hint, lv_color_hex(s_audio_vol_save_failed ? 0xE8B546 : 0xA9B0A4), 0);
    } else if(next == WARDROBE) {
        uint8_t fur = 0, hat = 0, neck = 0;
        chick_scene_get_wardrobe(&fur, &hat, &neck);
        static const uint32_t fur_hex[CHICK_FUR_COUNT] = {0xFFD44A, 0xFFC6D6, 0xFDF8EC};
        static const uint32_t fur_bd[CHICK_FUR_COUNT]  = {0xE0A820, 0xE892AE, 0xD8C4A8};

        /* Warm sunlit rounded preview card (strictly inside safe area) */
        lv_obj_t *prev = lv_obj_create(s_content);
        lv_obj_set_pos(prev, 22, 4); lv_obj_set_size(prev, 318, 128);
        lv_obj_set_style_bg_color(prev, lv_color_hex(0xD8EFFB), 0);
        lv_obj_set_style_bg_grad_color(prev, lv_color_hex(0xB8DF84), 0);
        lv_obj_set_style_bg_grad_dir(prev, LV_GRAD_DIR_VER, 0);
        lv_obj_set_style_bg_opa(prev, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(prev, 32, 0);
        lv_obj_set_style_border_width(prev, 2, 0);
        lv_obj_set_style_border_color(prev, lv_color_hex(0xECDAC0), 0);
        lv_obj_set_style_pad_all(prev, 0, 0);
        lv_obj_set_scrollable(prev, false);

        /* Equipped fur swatch + hat/neck preview icons */
        lv_obj_t *sw = lv_obj_create(prev);
        lv_obj_set_pos(sw, 26, 20); lv_obj_set_size(sw, 56, 56);
        lv_obj_set_style_radius(sw, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(sw, lv_color_hex(fur_hex[fur < CHICK_FUR_COUNT ? fur : 0]), 0);
        lv_obj_set_style_border_width(sw, 3, 0);
        lv_obj_set_style_border_color(sw, lv_color_hex(fur_bd[fur < CHICK_FUR_COUNT ? fur : 0]), 0);
        lv_obj_set_scrollable(sw, false);

        const lv_image_dsc_t *hat_ic = wd_ui_get_icon(0, hat);
        if(hat_ic) {
            lv_obj_t *hi = lv_image_create(prev);
            lv_image_set_src(hi, hat_ic);
            lv_obj_set_pos(hi, 124, 16);
        }
        const lv_image_dsc_t *neck_ic = wd_ui_get_icon(1, neck);
        if(neck_ic) {
            lv_obj_t *ni = lv_image_create(prev);
            lv_image_set_src(ni, neck_ic);
            lv_obj_set_pos(ni, 214, 16);
        }
        char summary[96];
        snprintf(summary, sizeof(summary), "%s · %s · %s",
                 chick_wd_fur_name(fur), chick_wd_hat_name(hat), chick_wd_neck_name(neck));
        lv_obj_t *sum_lbl = label(prev, summary, 12, 92, 294);
        lv_obj_set_style_text_color(sum_lbl, lv_color_hex(0x4A331C), 0);
        lv_obj_set_style_text_align(sum_lbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(sum_lbl, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_height(sum_lbl, 28);

        /* 3 pill category tabs: 毛色 / 头饰 / 颈饰 */
        static const char *const tab_names[3] = {"毛色", "头饰", "颈饰"};
        for(unsigned t = 0; t < 3; t++) {
            lv_obj_t *tb = button(s_content, tab_names[t], 16 + (int)t * 112, 144, 104, 42, 410 + (int)t);
            lv_obj_set_style_radius(tb, 21, 0);
            lv_obj_set_style_bg_color(tb, lv_color_hex(s_wd_tab == t ? 0xE88D2A : 0xF3E6D0), 0);
            lv_obj_set_style_text_color(tb, lv_color_hex(s_wd_tab == t ? 0xFFFFFF : 0x5C4328), 0);
        }

        /* Horizontal card strip (3 cards visible at a time, smooth horizontal scroll) */
        lv_obj_t *strip = lv_obj_create(s_content);
        lv_obj_set_pos(strip, 12, 198); lv_obj_set_size(strip, 338, 110);
        lv_obj_set_style_bg_opa(strip, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(strip, 0, 0);
        lv_obj_set_style_pad_all(strip, 0, 0);
        lv_obj_set_scroll_dir(strip, LV_DIR_HOR);
        lv_obj_set_scrollbar_mode(strip, LV_SCROLLBAR_MODE_OFF);

        unsigned count = (s_wd_tab == 0) ? CHICK_FUR_COUNT : (s_wd_tab == 1 ? CHICK_HAT_COUNT : CHICK_NECK_COUNT);
        uint8_t active = (s_wd_tab == 0) ? fur : (s_wd_tab == 1 ? hat : neck);
        for(unsigned i = 0; i < count; i++) {
            bool sel = (i == active);
            lv_obj_t *card = lv_button_create(strip);
            lv_obj_set_pos(card, (int)i * 110 + 4, 4);
            lv_obj_set_size(card, 100, 100);
            lv_obj_set_style_radius(card, 18, 0);
            lv_obj_set_style_bg_color(card, lv_color_hex(sel ? 0xFFFDF8 : 0xF8EFE0), 0);
            lv_obj_set_style_border_width(card, sel ? 3 : 1, 0);
            lv_obj_set_style_border_color(card, lv_color_hex(sel ? 0xE88D2A : 0xE4D3BA), 0);
            lv_obj_set_style_shadow_width(card, 0, 0);
            lv_obj_set_style_pad_all(card, 0, 0);
            lv_obj_set_scrollable(card, false);
            lv_obj_add_event_cb(card, action, LV_EVENT_CLICKED, (void *)(intptr_t)(420 + (int)i));

            if(s_wd_tab == 0) {
                lv_obj_t *dot = lv_obj_create(card);
                lv_obj_set_pos(dot, 27, 10); lv_obj_set_size(dot, 44, 44);
                lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
                lv_obj_set_style_bg_color(dot, lv_color_hex(fur_hex[i]), 0);
                lv_obj_set_style_border_width(dot, 2, 0);
                lv_obj_set_style_border_color(dot, lv_color_hex(fur_bd[i]), 0);
                lv_obj_set_clickable(dot, false);
                lv_obj_set_scrollable(dot, false);
                static const char *const short_fur[3] = {"鹅黄", "樱花", "奶白"};
                lv_obj_t *nl = label(card, short_fur[i], 4, 62, 90);
                lv_obj_set_style_text_color(nl, lv_color_hex(0x4A331C), 0);
                lv_obj_set_style_text_align(nl, LV_TEXT_ALIGN_CENTER, 0);
                lv_obj_set_clickable(nl, false);
            } else {
                const lv_image_dsc_t *ic = (i > 0) ? wd_ui_get_icon((uint8_t)(s_wd_tab - 1u), (uint8_t)i) : NULL;
                if(ic) {
                    lv_obj_t *im = lv_image_create(card);
                    lv_image_set_src(im, ic);
                    lv_obj_set_pos(im, 16, 4);
                    lv_obj_set_clickable(im, false);
                }
                const char *nm = (s_wd_tab == 1) ? chick_wd_hat_name((uint8_t)i) : chick_wd_neck_name((uint8_t)i);
                lv_obj_t *nl = label(card, nm, 4, ic ? 68 : 34, 90);
                lv_obj_set_style_text_color(nl, lv_color_hex(0x4A331C), 0);
                lv_obj_set_style_text_align(nl, LV_TEXT_ALIGN_CENTER, 0);
                lv_obj_set_clickable(nl, false);
            }
            if(sel) {
                lv_obj_t *chk = lv_obj_create(card);
                lv_obj_set_pos(chk, 72, 4); lv_obj_set_size(chk, 22, 22);
                lv_obj_set_style_radius(chk, LV_RADIUS_CIRCLE, 0);
                lv_obj_set_style_bg_color(chk, lv_color_hex(0xE88D2A), 0);
                lv_obj_set_style_border_width(chk, 0, 0);
                lv_obj_set_style_pad_all(chk, 0, 0);
                lv_obj_set_clickable(chk, false);
                lv_obj_set_scrollable(chk, false);
                lv_obj_t *ok = lv_label_create(chk);
                lv_label_set_text(ok, LV_SYMBOL_OK);
                lv_obj_set_style_text_font(ok, &lv_font_montserrat_14, 0);
                lv_obj_set_style_text_color(ok, lv_color_hex(0xFFFFFF), 0);
                lv_obj_center(ok);
            }
        }

        /* Bottom primary button (y=320..364 -> screen y=414..458, well inside 111px safe area!) */
        lv_obj_t *done = button(s_content, "穿戴中", 91, 320, 180, 44, 430);
        lv_obj_set_style_radius(done, 22, 0);
        lv_obj_set_style_bg_color(done, lv_color_hex(0xE88D2A), 0);
        lv_obj_set_style_text_color(done, lv_color_hex(0xFFFFFF), 0);
    } else label(s_content, "更新功能待接入", 8, 40, 346);
}
bool watch_settings_active(void) { return s_active; }
unsigned watch_settings_brightness(void) { return s_brightness; }
void watch_settings_exit(void)
{
    if(s_keyboard) { lv_obj_delete(s_keyboard); s_keyboard = NULL; }
    s_password = NULL;
    if(s_content) lv_obj_clean(s_content);
    s_page = HOME;
    s_active = false;
    watch_clock_settings_close();
}
void watch_settings_back(void)
{
    if(!s_active) return;
    if(s_page == WEATHER_SEARCH) { s_search_results_mode = false; page(WEATHER_CITY); return; }
    if(s_page == WEATHER_CITY) { page(WEATHER); return; }
    if(s_page != HOME) { s_waiting = false; page(HOME); return; }
    watch_settings_exit();
}
static void maybe_sleep_boot_timer(void)
{
    if(!s_timer || !s_blanked || s_active || !watch_power_deep_idle_enabled()) return;
    if(s_boot_pressed || !gpio_get_level(GPIO_NUM_0)) return;
    if(s_boot_burst && (int32_t)(lv_tick_get() - s_boot_burst_until) < 0) return;
    s_boot_burst = false;
    if(watch_power_arm_boot_irq(true)) lv_timer_pause(s_timer);
}
static void boot_wake_cb(unsigned events)
{
    if(!(events & WATCH_WAKE_BOOT) || !s_timer) return;
    s_boot_burst = true;
    s_boot_burst_until = lv_tick_get() + 1500;
    lv_timer_resume(s_timer);
    lv_timer_ready(s_timer);
}
void watch_settings_set_blanked(bool blanked)
{
    s_blanked = blanked;
    if(!s_timer) return;
    if(!blanked) {
        s_boot_burst = false;
        watch_power_arm_boot_irq(false);
        lv_timer_resume(s_timer);
        return;
    }
    maybe_sleep_boot_timer();
}
static void tick(lv_timer_t *timer)
{
    (void)timer;
    bool down = !gpio_get_level(GPIO_NUM_0);
    if(down != s_boot_pressed && lv_tick_get() - s_boot_edge > 50) {
        s_boot_edge = lv_tick_get(); s_boot_pressed = down;
        if(!down) {
            lv_display_trigger_activity(NULL);
            if(s_active) watch_settings_back();
            else { s_active = true; s_waiting = false; watch_clock_settings_open(s_screen); page(HOME); }
        }
    }
    if(!s_active) { maybe_sleep_boot_timer(); return; }
    if(lv_display_get_inactive_time(NULL) > 60000) {
        watch_settings_exit(); return;
    }
    watch_wifi_status_t status; watch_wifi_status(&status);
    if(status.revision != s_revision && (s_page == NETWORK || s_page == RESULT)) {
        if(status.state != WATCH_WIFI_CONNECTING && status.state != WATCH_WIFI_SCANNING) s_waiting = false;
        page(s_page);
        return;
    }
    watch_weather_snapshot_t weather; watch_weather_snapshot(&weather);
    if((weather.revision != s_weather_rev && (s_page == HOME || s_page == WEATHER || s_page == WEATHER_CITY)) ||
       (weather.search_revision != s_weather_search_rev && s_page == WEATHER_SEARCH && s_search_results_mode)) {
        page(s_page);
    }
}
void watch_settings_init(void)
{
    for(unsigned i=0; i<31; i++) letter_ctrl[i] = 1 | LV_BUTTONMATRIX_CTRL_POPOVER;
    letter_ctrl[19] = letter_ctrl[27] = 2;
    letter_ctrl[28] = letter_ctrl[30] = 2; letter_ctrl[29] = 5;
    for(unsigned i=0; i<33; i++) symbol_ctrl[i] = 1 | LV_BUTTONMATRIX_CTRL_POPOVER;
    symbol_ctrl[29] = 2; symbol_ctrl[30] = symbol_ctrl[32] = 2; symbol_ctrl[31] = 5;
    s_ready = watch_wifi_init() == ESP_OK;
    nvs_handle_t nvs; uint8_t brightness;
    if(nvs_open("pet_display", NVS_READONLY, &nvs) == ESP_OK) {
        if(nvs_get_u8(nvs, "brightness", &brightness) == ESP_OK && brightness >= 10 && brightness <= 100)
            s_brightness = brightness;
        uint8_t enabled;
        if(nvs_get_u8(nvs, "home_clock", &enabled) == ESP_OK && enabled <= 1)
            s_home_clock_enabled = enabled;
        nvs_close(nvs);
    }
    watch_home_clock_set_enabled(s_home_clock_enabled);
    gpio_config_t cfg = {.pin_bit_mask = 1ULL << GPIO_NUM_0, .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_DISABLE};
    gpio_config(&cfg);
    s_screen = lv_obj_create(NULL); lv_obj_set_style_bg_color(s_screen, lv_color_hex(0x090B0B), 0);
    lv_obj_set_style_text_color(s_screen, lv_color_hex(0xF3F5F2), 0);
    lv_obj_set_style_text_font(s_screen, &watch_font_24, 0); lv_obj_set_scrollable(s_screen, false);
    s_back_btn = button(s_screen, LV_SYMBOL_LEFT, 56, 40, 48, 48, 13);
    s_title = label(s_screen, "设置", 120, 50, 234);
    s_content = lv_obj_create(s_screen); lv_obj_set_pos(s_content, 24, 94); lv_obj_set_size(s_content, 362, 380);
    lv_obj_set_style_bg_opa(s_content, LV_OPA_TRANSP, 0); lv_obj_set_style_border_width(s_content, 0, 0);
    lv_obj_set_style_pad_all(s_content, 0, 0); lv_obj_set_scrollable(s_content, false);
    s_timer = lv_timer_create(tick, 50, NULL);
    watch_power_register_wake_cb(boot_wake_cb);
    if(!s_ready) { /* Initialization failure is shown instead of a fake connection state. */
        s_status.state = WATCH_WIFI_FAILED;
    }
}
