/* Native two-window preview of the firmware's actual widgets and pet scene.
 * Fixed demonstration data; no hardware/network/storage access. */
#include "lvgl.h"
#include "pet.h"
#include "watch_home_clock.h"
#include "watch_power.h"
#include "watch_audio.h"
#include <SDL.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <string.h>
#include "chick_vec/chick_scene.h"
#include "chick_vec/chick_weather.h"
static int preview_hour=8, preview_min=30, weather;
static SDL_atomic_t next_time, next_weather, toggle_demo;
static int times[]={450,630,900,1050,1110,1170,1260,1410};
static SDL_atomic_t toggle_scene, preview_peck, preview_activity, preview_catch;
static SDL_atomic_t toggle_mute, vol_delta, preview_sfx;
static SDL_atomic_t preview_coop, preview_hungry, preview_season, preview_outfit;
static int SDLCALL preview_key(void *unused, SDL_Event *e)
{
    (void)unused;
    if(e->type==SDL_KEYDOWN && !e->key.repeat) {
        if(e->key.keysym.sym==SDLK_t) SDL_AtomicSet(&next_time,1);
        if(e->key.keysym.sym==SDLK_w) SDL_AtomicSet(&next_weather,1);
        if(e->key.keysym.sym==SDLK_d) SDL_AtomicSet(&toggle_demo,1);
        if(e->key.keysym.sym==SDLK_b) SDL_AtomicSet(&preview_catch,1);
        if(e->key.keysym.sym==SDLK_f) SDL_AtomicSet(&preview_coop,1);
        if(e->key.keysym.sym==SDLK_h) SDL_AtomicSet(&preview_hungry,1);
        if(e->key.keysym.sym==SDLK_g) SDL_AtomicSet(&preview_season,1);
        if(e->key.keysym.sym==SDLK_o) SDL_AtomicSet(&preview_outfit,1);
        if(e->key.keysym.sym==SDLK_m) SDL_AtomicSet(&toggle_mute,1);
        if(e->key.keysym.sym==SDLK_s) SDL_AtomicSet(&preview_sfx,1);
        if(e->key.keysym.sym==SDLK_LEFTBRACKET) SDL_AtomicSet(&vol_delta,-10);
        if(e->key.keysym.sym==SDLK_RIGHTBRACKET) SDL_AtomicSet(&vol_delta,10);
    }
    if(e->type==SDL_KEYDOWN && !e->key.repeat && e->key.keysym.sym==SDLK_n) SDL_AtomicSet(&toggle_scene,1);
    if(e->type==SDL_KEYDOWN && !e->key.repeat && e->key.keysym.sym==SDLK_p) SDL_AtomicSet(&preview_peck,1);
    if(e->type==SDL_KEYDOWN && !e->key.repeat && e->key.keysym.sym>=SDLK_1 && e->key.keysym.sym<=SDLK_5)
        SDL_AtomicSet(&preview_activity,e->key.keysym.sym-SDLK_0);
    return 1;
}
int chick_preview_minute(void){return preview_hour*60+preview_min;}
int chick_preview_weather(void){return weather;}
bool watch_settings_active(void){return false;}
#ifndef WATCH_PREVIEW_VERSION
#define WATCH_PREVIEW_VERSION "1.2.0"
#endif
esp_err_t watch_power_client_create(const char *n,unsigned r,watch_power_client_t *p){(void)n;(void)r;*p=(void*)1;return 0;}
esp_err_t watch_power_client_acquire(watch_power_client_t p){(void)p;return 0;}
esp_err_t watch_power_client_release(watch_power_client_t p){(void)p;return 0;}
bool watch_steps_get(uint32_t *s,bool *f){*s=10000;*f=false;return true;}
static uint32_t mask_pixels[410*502];
static lv_image_dsc_t mask={.header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_ARGB8888,.w=410,.h=502,.stride=410*4},.data_size=410*502*4,.data=(const uint8_t*)mask_pixels};
static void corners(lv_obj_t *screen)
{
    lv_obj_t *image=lv_image_create(screen);lv_image_set_src(image,&mask);
    lv_obj_set_clickable(image,false);lv_obj_set_pos(image,0,0);
}
int main(int argc, char **argv)
{
    if(SDL_getenv("CHICK_PREVIEW_RAIN")) weather=SKY_RAIN;
    for(int i=1;i<argc;i++) {
        if(strcmp(argv[i],"--night")==0) preview_hour=23;
        else if(strcmp(argv[i],"--rain")==0) weather=SKY_RAIN;
    }
    lv_init();
    watch_audio_init();
    for(int y=0;y<502;y++)for(int x=0;x<410;x++) {
        if((x<111||x>299)&&(y<111||y>391)) {
            int dx=x-(x<111?111:299),dy=y-(y<111?111:391);
            if(dx*dx+dy*dy>111*111)mask_pixels[y*410+x]=0xff232323;
        }
    }
    struct tm t={.tm_hour=preview_hour,.tm_min=30,.tm_mon=9,.tm_mday=18,.tm_wday=0};
    lv_display_t *home=lv_sdl_window_create(410,502);lv_display_set_default(home);
    if(!home) return 1;
    lv_sdl_window_set_title(home,"Chick Watch " WATCH_PREVIEW_VERSION " - Home (DEMO data)");
    SDL_SetWindowPosition(lv_sdl_window_get_window(home),650,120);
    pet_create(lv_screen_active(),410,502);
    if(!chick_scene_ready()) return 2;
    watch_home_clock_create(lv_screen_active());watch_home_clock_update(&t,true);corners(lv_screen_active());
    lv_indev_t *mouse=lv_sdl_mouse_create();lv_indev_set_display(mouse,home);
    lv_display_t *standby=lv_sdl_window_create(410,502);lv_display_set_default(standby);
    if(!standby) return 1;
    lv_sdl_window_set_title(standby,"Chick Watch " WATCH_PREVIEW_VERSION " - Standby (DEMO data)");
    SDL_SetWindowPosition(lv_sdl_window_get_window(standby),220,120);
    lv_obj_t *screen=lv_screen_active();lv_obj_set_style_bg_color(screen,lv_color_black(),0);
    lv_obj_set_style_bg_opa(screen,LV_OPA_COVER,0);lv_obj_set_scrollable(screen,false);
    watch_standby_face_create(screen);watch_standby_face_update(&t,true);corners(screen);
    watch_status_set_power(LV_SYMBOL_BATTERY_3 "  75%");
    SDL_AddEventWatch(preview_key,NULL);
    SDL_RaiseWindow(lv_sdl_window_get_window(home));
    bool demo=false;
    uint32_t began=0;
    for(;;){
        int minute=chick_preview_minute();
        if(SDL_AtomicCAS(&toggle_demo,1,0)) { demo=!demo; began=lv_tick_get(); }
        if(SDL_AtomicCAS(&toggle_scene,1,0)) { demo=false; minute=preview_hour==23?510:1410; }
        if(SDL_AtomicCAS(&next_weather,1,0)) { demo=false; weather=(weather+1)%4; }
        if(SDL_AtomicCAS(&next_time,1,0)) {
            demo=false;
            unsigned i=0;
            while(i<8 && times[i]<=minute) ++i;
            minute=times[i%8];
        }
        if(demo) {
            uint32_t ms=lv_tick_elaps(began)%60000;
            minute=420+ms*1020/60000;
            weather=ms<8000?0:ms<14000?1:ms<24000?2:ms<34000?3:0;
        }
        if(minute!=chick_preview_minute()) {
            t.tm_hour=preview_hour=minute/60;
            t.tm_min=preview_min=minute%60;
            watch_home_clock_update(&t,true);watch_standby_face_update(&t,true);
        }
        if(SDL_AtomicCAS(&preview_peck,1,0)) chick_scene_preview_peck();
        if(SDL_AtomicCAS(&preview_catch,1,0)) chick_scene_preview_catch();
        if(SDL_AtomicCAS(&preview_coop,1,0)) chick_scene_preview_toggle_coop();
        if(SDL_AtomicCAS(&preview_hungry,1,0)) chick_scene_preview_hungry();
        if(SDL_AtomicCAS(&preview_season,1,0)) chick_scene_preview_cycle_season();
        if(SDL_AtomicCAS(&preview_outfit,1,0)) chick_scene_preview_cycle_outfit();
        if(SDL_AtomicCAS(&toggle_mute,1,0)) {
            bool next=!watch_audio_is_enabled();
            watch_audio_set_enabled(next);
            printf("[preview] audio %s (vol=%u%%)\n", next?"ON":"MUTED", (unsigned)watch_audio_get_volume());
            if(next) watch_audio_play_preview();
        }
        int dv=SDL_AtomicSet(&vol_delta,0);
        if(dv) {
            int nv=(int)watch_audio_get_volume()+dv;
            if(nv<(int)WATCH_AUDIO_MIN_VOLUME) nv=WATCH_AUDIO_MIN_VOLUME;
            if(nv>(int)WATCH_AUDIO_MAX_VOLUME) nv=WATCH_AUDIO_MAX_VOLUME;
            watch_audio_set_volume((uint8_t)nv, false);
            printf("[preview] audio volume %d%%\n", nv);
            watch_audio_play_preview();
        }
        if(SDL_AtomicCAS(&preview_sfx,1,0)) watch_audio_play_preview();
        int action=SDL_AtomicSet(&preview_activity,0);
        if(action) chick_scene_preview_activity(action);
        uint32_t delay=lv_timer_handler();SDL_Delay(delay==LV_NO_TIMER_READY?20:LV_MIN(delay,20));
    }
}
