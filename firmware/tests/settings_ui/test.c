#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../../main/watch_settings.c"
#include "../../main/watch_home_clock.c"
static watch_wifi_status_t fake;
static watch_weather_snapshot_t fake_weather;
static bool test_weather_city_save_fail;
static unsigned test_weather_refresh_calls, test_weather_search_calls;
static uint32_t fake_steps;
static bool steps_available=true, steps_save_failed=false;
bool watch_steps_get(uint32_t *steps,bool *saved){*steps=fake_steps;*saved=steps_save_failed;return steps_available;}
static bool test_offline_save_fail;
static bool test_wifi_toggle_fail;
static bool fake_audio_enabled=WATCH_AUDIO_DEFAULT_ENABLED;
static uint8_t fake_audio_vol=WATCH_AUDIO_DEFAULT_VOLUME;
static bool test_audio_save_fail;
static unsigned test_audio_preview_calls;
int test_gpio_level=1;
static uint32_t pixels[410*502];

static uint8_t fake_wd_fur, fake_wd_hat, fake_wd_neck;
void chick_scene_get_wardrobe(uint8_t *f,uint8_t *h,uint8_t *n){if(f)*f=fake_wd_fur;if(h)*h=fake_wd_hat;if(n)*n=fake_wd_neck;}
void chick_scene_set_wardrobe(uint8_t f,uint8_t h,uint8_t n){fake_wd_fur=f;fake_wd_hat=h;fake_wd_neck=n;}
void chick_battle_request_start(void){}
void chick_battle_request_stop(void){}
bool chick_wd_decode_icon(uint8_t s,uint8_t id,uint8_t *b,size_t c,lv_image_dsc_t *d){(void)s;(void)id;(void)b;(void)c;(void)d;return false;}
const char *chick_wd_fur_name(uint8_t id){static const char *k[]={"原色鹅黄","樱花粉","奶白棉花"};return id<3?k[id]:k[0];}
const char *chick_wd_hat_name(uint8_t id){static const char *k[]={"无","草帽","蝴蝶结","墨镜","针织帽"};return id<5?k[id]:k[0];}
const char *chick_wd_neck_name(uint8_t id){static const char *k[]={"无","领结","花边领","红领巾","围巾"};return id<5?k[id]:k[0];}
esp_err_t watch_audio_init(void){return 0;}
void watch_audio_play(chick_sfx_id_t id,uint8_t p,uint32_t s){(void)id;(void)p;(void)s;}
void watch_audio_play_preview(void){test_audio_preview_calls++;}
void watch_audio_stop(void){}
void watch_audio_set_night_quiet(bool q){(void)q;}
bool watch_audio_is_enabled(void){return fake_audio_enabled;}
uint8_t watch_audio_get_volume(void){return fake_audio_vol;}
bool watch_audio_is_ready(void){return true;}
esp_err_t watch_audio_set_enabled(bool en){if(test_audio_save_fail)return -1;fake_audio_enabled=en;return 0;}
esp_err_t watch_audio_set_volume(uint8_t vol,bool persist){if(persist&&test_audio_save_fail)return -1;fake_audio_vol=vol;return 0;}

esp_err_t watch_weather_init(void){return 0;}
void watch_weather_network_ready(void){}
void watch_weather_set_blanked(bool b){(void)b;}
esp_err_t watch_weather_request_refresh(void){test_weather_refresh_calls++;fake_weather.state=WATCH_WEATHER_UPDATING;fake_weather.revision++;return 0;}
esp_err_t watch_weather_request_search(const char *q){test_weather_search_calls++;snprintf(fake_weather.search_query,sizeof(fake_weather.search_query),"%s",q);fake_weather.search_state=WATCH_SEARCH_BUSY;snprintf(fake_weather.search_message,sizeof(fake_weather.search_message),"正在搜索城市…");fake_weather.search_revision++;return 0;}
esp_err_t watch_weather_set_city(const watch_weather_city_t *city){if(test_weather_city_save_fail){fake_weather.city_save_failed=true;fake_weather.revision++;return -1;}fake_weather.city=*city;fake_weather.city_save_failed=false;fake_weather.revision++;return 0;}
void watch_weather_snapshot(watch_weather_snapshot_t *out){*out=fake_weather;}
bool watch_weather_scene_sky(chick_weather_t *out){(void)out;return false;}

esp_err_t watch_wifi_init(void){return 0;}
esp_err_t watch_wifi_set_offline_auto_off(bool enabled){if(test_offline_save_fail)return -1;fake.offline_auto_off=enabled;return 0;}
esp_err_t watch_wifi_scan(void){return 0;}
esp_err_t watch_wifi_connect(const wifi_ap_record_t *ap,const char *p){(void)ap;(void)p;return 0;}
esp_err_t watch_wifi_set_enabled(bool enabled){if(test_wifi_toggle_fail)return -1;fake.enabled=enabled;return 0;}
void watch_wifi_status(watch_wifi_status_t *out){*out=fake;}
void watch_clock_settings_open(lv_obj_t *screen){lv_screen_load(screen);}
void watch_clock_settings_close(void){}
bool watch_power_deep_idle_enabled(void){return true;}
bool watch_power_arm_boot_irq(bool enable){(void)enable;return false;}
esp_err_t watch_power_register_wake_cb(watch_wake_cb_t cb){(void)cb;return 0;}
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *p){
 for(int y=a->y1;y<=a->y2;y++)for(int x=a->x1;x<=a->x2;x++)pixels[y*410+x]=((uint32_t*)p)[(y-a->y1)*(a->x2-a->x1+1)+x-a->x1];
 lv_display_flush_ready(d);
}
static void image(const char *name){
 lv_obj_update_layout(s_screen);lv_refr_now(NULL);
 char path[512];snprintf(path,sizeof(path),"%s/%s.ppm",getenv("WATCH_TEST_OUTPUT"),name);
 FILE *f=fopen(path,"wb");assert(f);fprintf(f,"P6\n410 502\n255\n");
 for(unsigned i=0;i<410*502;i++){
  int x=i%410,y=i/410;uint8_t rgb[]={(pixels[i]>>16)&255,(pixels[i]>>8)&255,pixels[i]&255};
  if((x<111||x>299)&&(y<111||y>391)){
   int dx=x-(x<111?111:299),dy=y-(y<111?111:391);
   if(dx*dx+dy*dy>111*111)rgb[0]=rgb[1]=rgb[2]=35;
  }
  fwrite(rgb,1,3,f);
 }fclose(f);
}
static void safe_point(int x,int y){
 assert(x>=8&&x<=401&&y>=8&&y<=493);
 if((x<111||x>299)&&(y<111||y>391)){
  int dx=x-(x<111?111:299),dy=y-(y<111?111:391);
  assert(dx*dx+dy*dy<=103*103);
 }
}
static void safe_control(lv_obj_t *obj){
 lv_area_t a;lv_obj_get_coords(obj,&a);
 safe_point(a.x1,a.y1);safe_point(a.x2,a.y1);safe_point(a.x1,a.y2);safe_point(a.x2,a.y2);
}
static void safe_page(void){
 lv_obj_update_layout(s_screen);
 safe_control(lv_obj_get_child(s_screen,0));
 for(unsigned i=0;i<lv_obj_get_child_count(s_content);i++){
  lv_obj_t *child=lv_obj_get_child(s_content,i);
  if(lv_obj_check_type(child,&lv_button_class)||lv_obj_check_type(child,&lv_textarea_class))safe_control(child);
 }
 if(s_keyboard)safe_control(s_keyboard);
}
static void key(unsigned index){lv_buttonmatrix_set_selected_button(s_keyboard,index);lv_obj_send_event(s_keyboard,LV_EVENT_VALUE_CHANGED,NULL);}
int main(void){
 lv_init();lv_display_t *d=lv_display_create(410,502);lv_display_set_color_format(d,LV_COLOR_FORMAT_XRGB8888);
 fake.enabled=true;
 lv_draw_buf_t *draw=lv_draw_buf_create(410,502,LV_COLOR_FORMAT_XRGB8888,LV_STRIDE_AUTO);assert(draw);
 lv_display_set_draw_buffers(d,draw,NULL);lv_display_set_render_mode(d,LV_DISPLAY_RENDER_MODE_FULL);lv_display_set_flush_cb(d,flush);
 lv_obj_t *pet=lv_screen_active();watch_home_clock_create(pet);
 struct tm t={.tm_hour=23,.tm_min=59,.tm_mon=11,.tm_mday=31,.tm_wday=4};
 watch_home_clock_update(&t,true);lv_obj_update_layout(pet);
 assert(!strcmp(lv_label_get_text(s_time),"23:59"));
 safe_control(s_steps);
 assert(!strcmp(lv_label_get_text(s_steps),"0 步"));
 fake_steps=UINT32_MAX;steps_save_failed=true;watch_home_clock_update(&t,true);lv_obj_update_layout(pet);safe_control(s_steps);
 lv_point_t step_size;lv_text_get_size(&step_size,lv_label_get_text(s_steps),&watch_step_numbers_30,0,0,1000,0);assert(step_size.x<=290);
 steps_available=false;watch_home_clock_update(&t,true);assert(!strcmp(lv_label_get_text(s_steps),"计步暂不可用"));
 steps_available=true;fake_steps=1234;steps_save_failed=false;watch_home_clock_update(&t,true);

 assert(!strcmp(lv_label_get_text(s_date),"12月31日 周四"));safe_control(s_time);safe_control(s_date);
 t.tm_hour=0;t.tm_min=0;t.tm_mon=0;t.tm_mday=1;t.tm_wday=5;
 watch_home_clock_update(&t,true);assert(!strcmp(lv_label_get_text(s_date),"1月1日 周五"));
 for(int month=0;month<12;month++)for(int day=1;day<=31;day++)for(int weekday=0;weekday<7;weekday++){
  t.tm_mon=month;t.tm_mday=day;t.tm_wday=weekday;watch_home_clock_update(&t,true);
  lv_point_t size;lv_text_get_size(&size,lv_label_get_text(s_date),&watch_date_26,0,0,1000,0);assert(size.x<=290);
  lv_obj_update_layout(pet);safe_control(s_date);
 }
 watch_home_clock_update(&t,false);assert(!strcmp(lv_label_get_text(s_time),"--:--"));assert(!strlen(lv_label_get_text(s_date)));
 for(int h=0;h<24;h++)for(int m=0;m<60;m++){
  t.tm_hour=h;t.tm_min=m;watch_home_clock_update(&t,true);lv_obj_update_layout(pet);
  lv_point_t size;lv_text_get_size(&size,lv_label_get_text(s_time),&watch_cartoon_68,0,0,1000,0);assert(size.x<=290);safe_control(s_time);
 }
 s_screen=pet;lv_obj_set_style_bg_color(pet,lv_color_hex(0x73CFF3),0);
 t.tm_hour=8;t.tm_min=30;t.tm_mon=9;t.tm_mday=12;t.tm_wday=1;watch_home_clock_update(&t,true);image("home-clock");
 fake_steps=UINT32_MAX;steps_save_failed=true;watch_home_clock_update(&t,true);lv_obj_update_layout(pet);safe_control(s_steps);image("steps-save-failed");
 steps_available=false;watch_home_clock_update(&t,true);lv_obj_update_layout(pet);safe_control(s_steps);image("steps-unavailable");
 steps_available=true;steps_save_failed=false;fake_steps=1234;watch_home_clock_update(&t,true);
 /* Both faces: real widgets, numeric extremes, battery/error states and
  * every minute movement. Check actual full widget bounds under the mask. */
 const char *batteries[]={LV_SYMBOL_BATTERY_3 "  75%",LV_SYMBOL_BATTERY_EMPTY " --%","USB","NO BATTERY",LV_SYMBOL_BATTERY_FULL "  100%  " LV_SYMBOL_CHARGE "  FULL"};
 lv_obj_t *standby=lv_obj_create(NULL);lv_obj_set_style_bg_color(standby,lv_color_black(),0);
 watch_standby_face_create(standby);lv_screen_load(standby);s_screen=standby;
 for(unsigned battery=0;battery<sizeof(batteries)/sizeof(batteries[0]);battery++) {
  watch_status_set_power(batteries[battery]);
  for(unsigned state=0;state<4;state++) {
   fake_steps=state==0?0:state==1?10000:UINT32_MAX;
   steps_available=state!=3;steps_save_failed=state==2;
   for(int minute=0;minute<9;minute++) {
    t.tm_min=minute;watch_home_clock_update(&t,true);watch_standby_face_update(&t,true);
    lv_obj_update_layout(standby);safe_control(s_face_row);safe_control(s_pill);safe_control(s_pill_text);
    lv_area_t a;lv_obj_get_coords(s_face_time,&a);
    int cx=(a.x1+a.x2)/2,cy=(a.y1+a.y2)/2;
    safe_point(cx-lv_obj_get_width(s_face_time),cy-lv_obj_get_height(s_face_time));
    safe_point(cx+lv_obj_get_width(s_face_time),cy+lv_obj_get_height(s_face_time));
    lv_obj_update_layout(pet);safe_control(s_steps);safe_control(s_home_power);safe_control(s_date);
   }
  }
 }
 steps_available=true;steps_save_failed=false;fake_steps=10000;
 t.tm_hour=8;t.tm_min=30;t.tm_mon=9;t.tm_mday=18;t.tm_wday=0;
 watch_status_set_power(batteries[0]);watch_standby_face_update(&t,true);image("standby-status");
 steps_save_failed=true;watch_standby_face_update(&t,true);image("standby-save-failed");
 steps_available=false;watch_standby_face_update(&t,true);image("standby-unavailable");
 watch_standby_face_update(NULL,false);assert(!strcmp(lv_label_get_text(s_face_time),"--:--"));
 steps_available=true;steps_save_failed=false;watch_home_clock_update(&t,true);
 s_screen=pet;lv_screen_load(pet);image("home-status");
 memset(&fake_weather,0,sizeof(fake_weather));
 fake_weather.city=*watch_weather_preset_at(0);
 snprintf(fake_weather.message,sizeof(fake_weather.message),"等待联网更新");
 watch_settings_init();s_active=true;lv_screen_load(s_screen);page(HOME);safe_page();image("settings");
 lv_obj_t *home_list=lv_obj_get_child(s_content,0);
 safe_control(home_list);
 lv_obj_t *row=lv_obj_get_child(home_list,3);
 lv_obj_t *sw=lv_obj_get_child(row,3);safe_control(sw);
 lv_obj_send_event(sw,LV_EVENT_VALUE_CHANGED,NULL);assert(!s_home_clock_enabled&&test_nvs_clock==0&&lv_obj_is_hidden(s_time));
 assert(lv_obj_is_hidden(s_steps)&&!lv_obj_is_hidden(s_home_power));
 assert(!lv_obj_is_hidden(s_pill));
 s_home_clock_enabled=true;watch_settings_init();assert(!s_home_clock_enabled);lv_screen_load(s_screen);page(HOME);
 home_list=lv_obj_get_child(s_content,0);
 test_nvs_fail=-1;lv_obj_send_event(lv_obj_get_child(home_list,3),LV_EVENT_CLICKED,NULL);
 assert(s_home_clock_save_failed&&!s_home_clock_enabled&&test_nvs_clock==0);safe_page();image("clock-save-failed");
 test_nvs_fail=0;home_list=lv_obj_get_child(s_content,0);
 lv_obj_send_event(lv_obj_get_child(home_list,3),LV_EVENT_CLICKED,NULL);
 assert(s_home_clock_enabled&&test_nvs_clock==1&&!lv_obj_is_hidden(s_time));
 assert(!lv_obj_is_hidden(s_steps)&&!lv_obj_is_hidden(s_home_power));safe_page();image("settings-clock-on");

 /* Sound subpage: switch, volume slider, audition preview, save failure & muted state */
 page(SOUND);safe_page();image("sound-on");
 page(HOME);
 { lv_obj_t *list = lv_obj_get_child(s_content, 0);
   lv_obj_t *wd_row = lv_obj_get_child(list, 5);
   lv_obj_send_event(wd_row, LV_EVENT_CLICKED, NULL);
   assert(s_page == WARDROBE); }
 safe_page();image("wardrobe-fur");
 { lv_obj_t *hat_tab = lv_obj_get_child(s_content, 2);
   lv_obj_send_event(hat_tab, LV_EVENT_CLICKED, NULL);
   assert(s_page == WARDROBE && s_wd_tab == 1); }
 safe_page();image("wardrobe-hat");
 { lv_obj_t *strip = lv_obj_get_child(s_content, 4);
   lv_obj_t *straw_card = lv_obj_get_child(strip, 1);
   lv_obj_send_event(straw_card, LV_EVENT_CLICKED, NULL);
   assert(fake_wd_hat == 1); }
 chick_scene_set_wardrobe(1,2,2);s_wd_tab=2;page(WARDROBE);safe_page();image("wardrobe-neck");
 watch_settings_back();assert(s_page==HOME);
 page(SOUND);
 assert(watch_audio_is_enabled()&&watch_audio_get_volume()==60);
 test_audio_preview_calls=0;
 lv_obj_send_event(lv_obj_get_child(s_content,3),LV_EVENT_CLICKED,NULL);
 assert(test_audio_preview_calls==1);
 lv_obj_t *vslider=lv_obj_get_child(s_content,2);
 assert(lv_obj_check_type(vslider,&lv_slider_class));
 lv_slider_set_value(vslider,80,LV_ANIM_OFF);
 lv_obj_send_event(vslider,LV_EVENT_VALUE_CHANGED,NULL);
 lv_obj_send_event(vslider,LV_EVENT_RELEASED,NULL);
 assert(watch_audio_get_volume()==80&&test_audio_preview_calls==2);
 test_audio_save_fail=true;
 lv_obj_send_event(lv_obj_get_child(s_content,0),LV_EVENT_CLICKED,NULL);
 assert(watch_audio_is_enabled()&&s_audio_save_failed);safe_page();image("sound-save-failed");
 test_audio_save_fail=false;
 lv_obj_send_event(lv_obj_get_child(s_content,0),LV_EVENT_CLICKED,NULL);
 assert(!watch_audio_is_enabled()&&!s_audio_save_failed);safe_page();image("sound-muted");
 lv_obj_send_event(lv_obj_get_child(s_content,0),LV_EVENT_CLICKED,NULL);
 assert(watch_audio_is_enabled()&&test_audio_preview_calls==3);
 watch_settings_back();assert(s_page==HOME);

 /* Weather pages: live data, stale/failure, offline, long city name, city picker, and search */
 fake_weather.has_data=true;fake_weather.stale=false;fake_weather.state=WATCH_WEATHER_OK;
 fake_weather.data.temp_c10=-17;fake_weather.data.humidity=55;fake_weather.data.wmo_code=0;fake_weather.data.is_day=1;
 strcpy(fake_weather.data.observed_at,"2026-12-27T08:30");
 fake_weather.data.day_count=3;
 strcpy(fake_weather.data.days[0].date,"2026-12-27");fake_weather.data.days[0].wmo_code=0;fake_weather.data.days[0].temp_min_c10=-41;fake_weather.data.days[0].temp_max_c10=39;
 strcpy(fake_weather.data.days[1].date,"2026-12-28");fake_weather.data.days[1].wmo_code=61;fake_weather.data.days[1].temp_min_c10=-16;fake_weather.data.days[1].temp_max_c10=94;
 strcpy(fake_weather.data.days[2].date,"2026-12-29");fake_weather.data.days[2].wmo_code=95;fake_weather.data.days[2].temp_min_c10=0;fake_weather.data.days[2].temp_max_c10=107;
 page(HOME);safe_page();image("settings-with-weather");
 page(WEATHER);safe_page();image("weather-ok");

 fake_weather.stale=true;fake_weather.state=WATCH_WEATHER_FAILED;
 strcpy(fake_weather.message,"更新失败，显示旧数据");
 page(WEATHER);safe_page();image("weather-stale-fail");

 fake.enabled=false;fake_weather.has_data=false;fake_weather.state=WATCH_WEATHER_FAILED;
 strcpy(fake_weather.message,"Wi-Fi 已关闭");
 page(WEATHER);safe_page();image("weather-offline");
 fake.enabled=true;

 /* Long city name truncation and safe bounds */
 strcpy(fake_weather.city.name,"San Francisco Bay Area Metropolitan");
 fake_weather.has_data=true;fake_weather.stale=false;fake_weather.state=WATCH_WEATHER_OK;
 page(WEATHER);safe_page();
 fake_weather.city=*watch_weather_preset_at(0);

 /* Preset city picker + NVS save failure */
 page(WEATHER_CITY);safe_page();image("weather-city");
 test_weather_city_save_fail=true;
 lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(s_content,2),1),LV_EVENT_CLICKED,NULL);
 assert(s_page==WEATHER_CITY && fake_weather.city_save_failed);safe_page();
 test_weather_city_save_fail=false;
 lv_obj_send_event(lv_obj_get_child(lv_obj_get_child(s_content,2),1),LV_EVENT_CLICKED,NULL);
 assert(s_page==WEATHER && !strcmp(fake_weather.city.name,"北京"));safe_page();

 /* City search keyboard + results + drill-down back navigation */
 s_search_results_mode=false;s_search_draft[0]=0;
 page(WEATHER_SEARCH);safe_page();image("weather-search-kb");
 lv_textarea_set_text(s_password,"Suzhou");
 submit_city_search();
 assert(s_page==WEATHER_SEARCH && s_search_results_mode && test_weather_search_calls==1);
 fake_weather.search_state=WATCH_SEARCH_OK;fake_weather.search_count=2;
 snprintf(fake_weather.search_message,sizeof(fake_weather.search_message),"找到 2 个城市");
 strcpy(fake_weather.search_results[0].name,"Suzhou");strcpy(fake_weather.search_results[0].region,"Jiangsu, CN");
 fake_weather.search_results[0].lat_e4=313041;fake_weather.search_results[0].lon_e4=1205954;
 strcpy(fake_weather.search_results[1].name,"Suzhou");strcpy(fake_weather.search_results[1].region,"Anhui, CN");
 fake_weather.search_results[1].lat_e4=336361;fake_weather.search_results[1].lon_e4=1169789;
 page(WEATHER_SEARCH);safe_page();image("weather-search-results");
 watch_settings_back();assert(s_page==WEATHER_CITY);
 watch_settings_back();assert(s_page==WEATHER);
 watch_settings_back();assert(s_page==HOME);
 fake.count=3;strcpy((char*)fake.aps[0].ssid,"Home Wi-Fi");fake.aps[0].authmode=WIFI_AUTH_WPA2_PSK;
 strcpy((char*)fake.aps[1].ssid,"Studio");strcpy((char*)fake.aps[2].ssid,"Guest");page(NETWORK);safe_page();
 for(unsigned i=0;i<2;i++){lv_obj_t *toggle=lv_obj_get_child(lv_obj_get_child(s_content,i),3);safe_control(toggle);assert(lv_obj_check_type(toggle,&lv_switch_class));}
 image("network");
 test_wifi_toggle_fail=true;lv_obj_send_event(lv_obj_get_child(s_content,0),LV_EVENT_CLICKED,NULL);assert(fake.enabled&&s_wifi_toggle_failed);assert(lv_obj_has_state(lv_obj_get_child(lv_obj_get_child(s_content,0),3),LV_STATE_CHECKED));safe_page();image("network-switch-failed");test_wifi_toggle_fail=false;
 lv_obj_send_event(lv_obj_get_child(s_content,0),LV_EVENT_CLICKED,NULL);assert(!fake.enabled);safe_page();
 lv_obj_send_event(lv_obj_get_child(s_content,0),LV_EVENT_CLICKED,NULL);assert(fake.enabled);safe_page();
 lv_obj_send_event(lv_obj_get_child(s_content,1),LV_EVENT_CLICKED,NULL);assert(fake.offline_auto_off);assert(lv_obj_has_state(lv_obj_get_child(lv_obj_get_child(s_content,1),3),LV_STATE_CHECKED));safe_page();image("network-offline-on");
 test_offline_save_fail=true;lv_obj_send_event(lv_obj_get_child(s_content,1),LV_EVENT_CLICKED,NULL);assert(fake.offline_auto_off&&s_offline_save_failed);safe_page();image("network-offline-save-failed");test_offline_save_fail=false;
 lv_obj_t *policy_switch=lv_obj_get_child(lv_obj_get_child(s_content,1),3);lv_obj_remove_state(policy_switch,LV_STATE_CHECKED);lv_obj_send_event(policy_switch,LV_EVENT_VALUE_CHANGED,NULL);assert(!fake.offline_auto_off);assert(!lv_obj_has_state(lv_obj_get_child(lv_obj_get_child(s_content,1),3),LV_STATE_CHECKED));safe_page();
 fake.enabled=false;fake.auto_stopped=true;page(NETWORK);safe_page();image("network-auto-stopped");fake.enabled=true;fake.auto_stopped=false;
 s_selected=fake.aps[0];page(PASSWORD);safe_page();image("password");
 key(0);assert(!strcmp(lv_textarea_get_text(s_password),"q"));
 key(19);assert(lv_keyboard_get_mode(s_keyboard)==LV_KEYBOARD_MODE_TEXT_UPPER);key(0);
 assert(!strcmp(lv_textarea_get_text(s_password),"qQ"));key(28);key(0);
 assert(!strcmp(lv_textarea_get_text(s_password),"qQ1"));
 lv_keyboard_set_mode(s_keyboard,LV_KEYBOARD_MODE_USER_1);key(0);key(29);
 assert(!strcmp(lv_textarea_get_text(s_password),"qQ1"));
 lv_textarea_set_text(s_password,"validpass");connect_selected();assert(s_page==RESULT&&s_waiting);
 fake.state=WATCH_WIFI_CONNECTED;strcpy(fake.ssid,"Home Wi-Fi");strcpy(fake.message,"下次开机会自动连接");s_waiting=false;
 page(RESULT);safe_page();image("connected");
 page(BRIGHTNESS);image("brightness");
 for(unsigned i=0;i<lv_obj_get_child_count(s_content);i++){
  lv_obj_t *child=lv_obj_get_child(s_content,i);
  if(lv_obj_check_type(child,&lv_slider_class)){
   assert(lv_slider_get_max_value(child)==100);lv_slider_set_value(child,100,LV_ANIM_OFF);
   lv_obj_send_event(child,LV_EVENT_VALUE_CHANGED,NULL);lv_obj_send_event(child,LV_EVENT_RELEASED,NULL);
   assert(watch_settings_brightness()==100);
  }
 }
 watch_settings_back();assert(s_page==HOME);watch_settings_back();assert(!s_active);
 lv_tick_inc(100);test_gpio_level=0;tick(NULL);lv_tick_inc(100);test_gpio_level=1;tick(NULL);
 assert(s_active&&s_page==HOME);
 page(PASSWORD);watch_settings_exit();assert(!s_active&&!s_password&&!s_keyboard);
 puts("PASS: all 1440 times fit, midnight rollover, invalid time, persisted switch and save failure; keyboard lower/upper/numeric/symbol/delete, connect, BOOT debounce/return, clear password on exit, both status faces, battery/step extremes, transformed clock and rounded boundaries, rendered screens");
}
