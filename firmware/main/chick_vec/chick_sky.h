#pragma once
#include "lvgl.h"
#include "chick_weather.h"
#include "weather_art.inc"
#include <math.h>
#include <stdlib.h>

/* Draw in logical watch coordinates, below clock labels and touch controls. */
typedef struct {
    lv_obj_t *back, *veil;
    int minute, cloud, shower, wet, night;
    uint32_t phase;
    bool splashing;
    bool has_phase;
} chick_sky_t;

static inline bool sky_hits(const lv_area_t *clip, int x1, int y1, int x2, int y2)
{
    return !(x2 < clip->x1 || x1 > clip->x2 || y2 < clip->y1 || y1 > clip->y2);
}

static void sky_box(lv_layer_t *l,int x,int y,int w,int h,int r,uint32_t color,int opa)
{
    if (opa<=0 || w<=0 || h<=0) return;
    if (!sky_hits(&l->_clip_area,x,y,x+w-1,y+h-1)) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color=lv_color_hex(color);
    d.bg_opa=opa;
    d.radius=r;
    lv_area_t a={x,y,x+w-1,y+h-1};
    lv_draw_rect(l,&d,&a);
}

static void sky_wash(lv_layer_t *l,int y,int end,uint32_t a,uint32_t b,int opacity)
{
    if (opacity<=0) return;
    if (!sky_hits(&l->_clip_area,0,y,409,end)) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa=opacity;
    d.bg_grad.dir=LV_GRAD_DIR_VER;
    d.bg_grad.stops_count=2;
    d.bg_grad.stops[0]=(lv_grad_stop_t){.color=lv_color_hex(a),.opa=255,.frac=0};
    d.bg_grad.stops[1]=(lv_grad_stop_t){.color=lv_color_hex(b),.opa=(end==501 || end==220)?255:0,.frac=255};
    lv_area_t area={0,y,409,end};
    lv_draw_rect(l,&d,&area);
}

static void sky_paint(lv_layer_t *l,int x,int y,const lv_image_dsc_t *src,int opacity)
{
    if (opacity<=0) return;
    int x2=x+(int)src->header.w-1, y2=y+(int)src->header.h-1;
    if (!sky_hits(&l->_clip_area,x,y,x2,y2)) return;
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src=src;
    d.opa=opacity;
    lv_area_t a={x,y,x2,y2};
    lv_draw_image(l,&d,&a);
}

static void sky_wash_fade(lv_layer_t *l,int y,int end,uint32_t color,int top_opa,int bot_opa)
{
    if (top_opa<=0 && bot_opa<=0) return;
    if (!sky_hits(&l->_clip_area,0,y,409,end)) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa=255;
    d.bg_grad.dir=LV_GRAD_DIR_VER;
    d.bg_grad.stops_count=2;
    d.bg_grad.stops[0]=(lv_grad_stop_t){.color=lv_color_hex(color),.opa=(lv_opa_t)top_opa,.frac=0};
    d.bg_grad.stops[1]=(lv_grad_stop_t){.color=lv_color_hex(color),.opa=(lv_opa_t)bot_opa,.frac=255};
    lv_area_t area={0,y,409,end};
    lv_draw_rect(l,&d,&area);
}

static void sky_ring(lv_layer_t *l,int cx,int cy,int rx,int ry,uint32_t color,int opa)
{
    if (opa<=0 || rx<=1 || ry<=1) return;
    if (!sky_hits(&l->_clip_area,cx-rx,cy-ry,cx+rx,cy+ry)) return;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa=LV_OPA_TRANSP;
    d.border_color=lv_color_hex(color);
    d.border_width=1;
    d.border_opa=(lv_opa_t)(opa>255?255:opa);
    d.radius=LV_RADIUS_CIRCLE;
    lv_area_t a={cx-rx,cy-ry,cx+rx,cy+ry};
    lv_draw_rect(l,&d,&a);
}

static const int16_t sky_coop_fireflies[5][2]={{56,318},{86,432},{354,412},{46,248},{356,330}};
static const int16_t sky_meadow_fireflies[5][2]={{62,340},{112,268},{338,312},{306,426},{84,438}};

static void sky_invalidate_box(lv_obj_t *obj,int x1,int y1,int x2,int y2)
{
    if (!obj) return;
    if (x1<0) x1=0;
    if (y1<0) y1=0;
    if (x2>409) x2=409;
    if (y2>501) y2=501;
    if (x1>x2 || y1>y2) return;
    lv_area_t a={x1,y1,x2,y2};
    lv_obj_invalidate_area(obj,&a);
}

static bool sky_firefly_state(const int16_t (*pts)[2],int i,uint32_t phase,int strength,
                              int *ox,int *oy,int *or_out,int *oopa)
{
    if (strength<=0) return false;
    float t=(float)phase * 0.1f;
    float spd=0.55f + (float)(i%3)*0.18f;
    float ph=t*spd + (float)i*1.73f;
    float glow=sinf(t*(0.95f + (float)i*0.21f) + (float)i*2.1f);
    if (glow<=0.05f) return false;
    float br=glow*glow;
    int opa=(int)(br * (float)strength);
    if (opa<8) return false;
    *ox=pts[i][0] + (int)(sinf(ph)*14.0f);
    *oy=pts[i][1] + (int)(cosf(ph*0.75f + 0.5f)*10.0f);
    *or_out=5 + (i%2);
    *oopa=opa;
    return true;
}

static bool sky_rain_streak(int i,uint32_t phase,int *ox,int *oy,int *olen)
{
    int y=(int)(((uint32_t)i*71u + phase*(uint32_t)(13+i%9)) % 500u);
    int x=(int)(((uint32_t)i*137u + 500u - (uint32_t)(y/4)) % 410u);
    if (x>208 && x<402 && y>248 && y<SHELTER_Y+6) return false;
    *ox=x;
    *oy=y;
    *olen=11 + i%7;
    return true;
}

static bool sky_lip_drop(uint32_t phase,int *oy,int *oh)
{
    int age=(int)(phase % 43u);
    if (age>=13) return false;
    int fall=age>7 ? age-7 : 0;
    *oy=260 + 6*fall*fall;
    *oh=fall ? 7 : 2 + age/2;
    return true;
}

static int sky_rect_area(const lv_area_t *a)
{
    return (int)(a->x2 - a->x1 + 1) * (int)(a->y2 - a->y1 + 1);
}

static lv_area_t sky_rect_union(const lv_area_t *a, const lv_area_t *b)
{
    lv_area_t u;
    u.x1 = a->x1 < b->x1 ? a->x1 : b->x1;
    u.y1 = a->y1 < b->y1 ? a->y1 : b->y1;
    u.x2 = a->x2 > b->x2 ? a->x2 : b->x2;
    u.y2 = a->y2 > b->y2 ? a->y2 : b->y2;
    return u;
}

/* Pack scattered rain dirty boxes into <= max_n rectangles so disp->inv_p never
 * overflows LV_INV_BUF_SIZE (32) and silently degrades to a full-screen redraw. */
static void sky_push_rain_box(lv_area_t *boxes,int *count,int max_n,int x1,int y1,int x2,int y2)
{
    if (x1<0) x1=0;
    if (y1<0) y1=0;
    if (x2>409) x2=409;
    if (y2>501) y2=501;
    if (x1>x2 || y1>y2) return;
    lv_area_t nb={x1,y1,x2,y2};
    for(int i=0;i<*count;i++) {
        if (nb.x1 <= boxes[i].x2 + 6 && nb.x2 + 6 >= boxes[i].x1 &&
            nb.y1 <= boxes[i].y2 + 6 && nb.y2 + 6 >= boxes[i].y1) {
            boxes[i]=sky_rect_union(&boxes[i],&nb);
            return;
        }
    }
    if (*count < max_n) {
        boxes[(*count)++]=nb;
        return;
    }
    int best_cost=0x7fffffff, best_a=-1, best_b=-1;
    int nb_area=sky_rect_area(&nb);
    for(int i=0;i<*count;i++) {
        lv_area_t u=sky_rect_union(&boxes[i],&nb);
        int cost=sky_rect_area(&u)-sky_rect_area(&boxes[i])-nb_area;
        if (cost<best_cost) { best_cost=cost; best_a=i; best_b=-1; }
    }
    for(int i=0;i<*count;i++) {
        int ai=sky_rect_area(&boxes[i]);
        for(int j=i+1;j<*count;j++) {
            lv_area_t u=sky_rect_union(&boxes[i],&boxes[j]);
            int cost=sky_rect_area(&u)-ai-sky_rect_area(&boxes[j]);
            if (cost<best_cost) { best_cost=cost; best_a=i; best_b=j; }
        }
    }
    if (best_b<0) {
        boxes[best_a]=sky_rect_union(&boxes[best_a],&nb);
    } else {
        boxes[best_a]=sky_rect_union(&boxes[best_a],&boxes[best_b]);
        boxes[best_b]=nb;
    }
}

static void sky_fireflies(lv_layer_t *l,uint32_t phase,int strength,bool coop)
{
    if (strength<=0) return;
    /* 5 ambient background fireflies placed along foliage/sky edges so they never
     * compete with the chick or the larger interactive target firefly. */
    const int16_t (*pts)[2]=coop ? sky_coop_fireflies : sky_meadow_fireflies;
    for(int i=0;i<5;i++) {
        int x,y,r_out,opa;
        if (!sky_firefly_state(pts,i,phase,strength,&x,&y,&r_out,&opa)) continue;
        if (!sky_hits(&l->_clip_area,x-r_out,y-r_out,x+r_out,y+r_out)) continue;
        sky_box(l,x-r_out,y-r_out,r_out*2,r_out*2,LV_RADIUS_CIRCLE,0xaef562,opa*42/255);
        sky_box(l,x-2,y-2,5,5,LV_RADIUS_CIRCLE,0xdfff88,opa*115/255);
        sky_box(l,x-1,y-1,2,2,LV_RADIUS_CIRCLE,0xffffe8,opa*210/255);
    }
}

static void sky_sun_params(int minute,int dark,int warm,int clear,int *ox,int *oy,int *oglow)
{
    if (dark>=170) { *ox=0; *oy=0; *oglow=0; return; }
    int edge=49-16*sky_ramp(warm,100,175)/255;
    *ox=minute<720?edge:410-edge;
    *oy=55+warm*160/255;
    int midday=minute<720 ? 255-sky_ramp(minute,640,720) : sky_ramp(minute,720,800);
    *oglow=clear*(170-dark)/170*midday/255;
}

static void sky_draw(lv_event_t *e)
{
    chick_sky_t *s=lv_event_get_user_data(e);
    lv_layer_t *l=lv_event_get_layer(e);
    const lv_area_t *clip=&l->_clip_area;
    if (s->night) {
        /* Soft top vignette over the bright coop roof + ambient night fireflies. */
        if (lv_event_get_target(e)==s->veil) {
            sky_wash_fade(l,0,210,0x0c1128,148,0);
            sky_fireflies(l,s->phase,235,true);
        }
        return;
    }
    chick_light_t light=chick_light(s->minute);
    int dark=light.dark, warm=light.warmth;
    if (lv_event_get_target(e)==s->veil) {
        /* Subtle top scrim on bright daytime sky for crisp clock & date legibility. */
        if (dark<120) sky_wash_fade(l,0,205,0x163458,(120-dark)*34/120,0);
        sky_wash(l,0,501,0x4a3b5e,0xff9842,warm/7);
        sky_wash(l,0,501,0x152048,0x122246,dark*2/5+(s->cloud-s->shower*235/255)/7);
        /* Ground-edge tint so foreground white flowers & leaves dim naturally into night/dusk. */
        if (dark>20) sky_wash_fade(l,350,501,0x0f1a3a,0,dark*3/5);
        if (warm>40) sky_wash_fade(l,370,501,0x4a3122,0,warm/5);
        /* Ambient moonlit meadow fireflies when dark enough and not raining */
        if (dark>=110 && s->shower<40) {
            int strength=(dark-110)*220/145;
            if (strength>220) strength=220;
            sky_fireflies(l,s->phase,strength,false);
        }
        if(s->splashing && sky_hits(clip,POOL_X-58,POOL_Y-28,POOL_X+58,POOL_Y+19)) {
            int r_age=s->phase%12;
            sky_ring(l,POOL_X,POOL_Y+2,16+r_age*3,4+r_age,0xebfdff,210-r_age*16);
            for(int i=0;i<6;i++) {
                int age=(s->phase+i*3)%10, sign=i%2?1:-1;
                int x=POOL_X+sign*(16+age*3+i*2);
                sky_box(l,x,POOL_Y-1-age*(10-age)*(i%3+1)/3,3,4,2,0xe8fdff,225-age*16);
            }
        }
        return;
    }
    sky_wash(l,0,310,0x134880,0x92c9e4,68);
    sky_wash(l,0,501,0xfc8e4d,0xffa845,warm/3);
    sky_wash(l,0,220,0x5a4a7c,0xff9c58,warm*4/5);
    sky_wash(l,221,302,0xff9c58,0xffca6e,warm*4/5);
    sky_wash(l,0,501,0x272452,0x122340,dark*3/4);
    sky_wash(l,0,310,0x080d36,0x4d468a,dark*4/5);
    int clear=255-s->cloud;
    if(dark<170) {
        int x,y,glow;
        sky_sun_params(s->minute,dark,warm,clear,&x,&y,&glow);
        if (glow>0 && sky_hits(clip,x-37,y-37,x+37,y+37)) {
            uint32_t sun_halo=warm>90 ? 0xffb35c : 0xffed94;
            uint32_t sun_mid =warm>90 ? 0xffcb6e : 0xffe598;
            uint32_t sun_core=warm>90 ? 0xffefb8 : 0xfff9ce;
            for(int r=37;r>=21;r-=8) sky_box(l,x-r,y-r,2*r,2*r,r,sun_halo,glow/8);
            sky_box(l,x-17,y-17,34,34,17,sun_mid,glow);
            sky_box(l,x-14,y-15,28,28,14,sun_core,glow);
        }
    }
    if(dark>80 && clip->y1<=226) {
        int a=(dark-80)*clear/175;
        if (a>0) {
            for(int i=0;i<28;i++) {
                int x=21+(i*97)%370,y=18+(i*i*13+i*3)%204;
                if (!sky_hits(clip,x-2,y-2,x+3,y+3)) continue;
                sky_box(l,x,y,2,2,1,0xfffbdc,a*(i%3+2)/4);
                if(i%6==0) {
                    sky_box(l,x-2,y,6,1,0,0xfffbdc,a/2);
                    sky_box(l,x,y-2,1,6,0,0xfffbdc,a/2);
                }
            }
            if (sky_hits(clip,316,38,354,76)) {
                sky_box(l,316,38,39,39,20,0xffefbb,a/7);
                sky_box(l,320,42,31,31,16,0xfff5c8,a);
                sky_box(l,326,50,6,6,3,0xefd79c,a/2);
                sky_box(l,333,61,4,4,2,0xefd79c,a/2);
            }
        }
    }
    sky_wash(l,0,501,0x39516b,0x688b9c,s->cloud/2);
    sky_wash(l,0,310,0x304964,0x91a8bb,s->cloud/2);
    sky_wash(l,0,501,0x495e89,0x417a86,s->shower/3);
    if(s->wet) {
        sky_paint(l,66,388,&sky_pool,s->wet);
        if(s->shower>30 && sky_hits(clip,83,401,207,433)) {
            /* Gentle concentric ripples on the rain puddle */
            for(int r=0;r<2;r++) {
                int age=(s->phase+r*9)%18;
                int rx=4+age*2, ry=2+age/2;
                int cx=r==0 ? 122 : 168, cy=r==0 ? 412 : 422;
                sky_ring(l,cx,cy,rx,ry,0xdff6ff,(18-age)*s->shower/28);
            }
        }
    }
    if(s->shower) {
        for(int i=0;i<24;i++) {
            int x,y,len;
            if (!sky_rain_streak(i,s->phase,&x,&y,&len)) continue;
            if (!sky_hits(clip,x-4,y-1,x+1,y+len+1)) continue;
            /* Keep rain streaks subtle over the top white clock digits */
            int opa=s->shower*(3+i%3)/9;
            if (y<206) opa=opa/4;
            lv_draw_line_dsc_t line;
            lv_draw_line_dsc_init(&line);
            line.p1=(lv_point_precise_t){x,y};
            line.p2=(lv_point_precise_t){x-3,y+len};
            line.color=lv_color_hex(0xe4f7ff);
            line.width=1;
            line.opa=(lv_opa_t)opa;
            lv_draw_line(l,&line);
        }
        sky_paint(l,204,202,&sky_cap,s->shower);
        sky_paint(l,244,248,&sky_stem,s->shower);
        /* One bead on the left lip, falling into the existing puddle. */
        int dy,dh;
        if (sky_lip_drop(s->phase,&dy,&dh) && sky_hits(clip,212,dy,215,dy+dh-1)) {
            sky_box(l,212,dy,4,dh,2,0xb4e8f5,s->shower*4/5);
            sky_box(l,213,dy,2,2,1,0xf4ffff,s->shower);
        }
    }
}

static lv_obj_t *sky_layer(lv_obj_t *parent,chick_sky_t *s)
{
    lv_obj_t *o=lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o,410,502);
    lv_obj_set_clickable(o,false);
    lv_obj_set_scrollable(o,false);
    lv_obj_add_event_cb(o,sky_draw,LV_EVENT_DRAW_MAIN,s);
    return o;
}

static int sky_toward(int v,int goal,int step)
{
    return v<goal-step ? v+step : v>goal+step ? v-step : goal;
}

static void sky_invalidate_rain_delta(lv_obj_t *back,uint32_t prev_phase,uint32_t cur_phase,int wet,int shower)
{
    if (!back) return;
    lv_area_t boxes[10];
    int count=0;
    for(int i=0;i<24;i++) {
        int px=0,py=0,plen=0, cx=0,cy=0,clen=0;
        bool has_p=sky_rain_streak(i,prev_phase,&px,&py,&plen);
        bool has_c=sky_rain_streak(i,cur_phase,&cx,&cy,&clen);
        if (has_p && has_c && cy>=py && abs(cx-px)<=12) {
            int x1=(px<cx?px:cx)-4, x2=(px>cx?px:cx)+1;
            int y1=py-1, y2=cy+clen+1;
            sky_push_rain_box(boxes,&count,10,x1,y1,x2,y2);
        } else {
            if (has_p) sky_push_rain_box(boxes,&count,10,px-4,py-1,px+1,py+plen+1);
            if (has_c) sky_push_rain_box(boxes,&count,10,cx-4,cy-1,cx+1,cy+clen+1);
        }
    }
    for(int i=0;i<count;i++) lv_obj_invalidate_area(back,&boxes[i]);
    if (wet>0 && shower>30) {
        sky_invalidate_box(back,83,401,207,433);
    }
    int py=0,ph=0, cy=0,ch=0;
    bool has_pd=sky_lip_drop(prev_phase,&py,&ph);
    bool has_cd=sky_lip_drop(cur_phase,&cy,&ch);
    if (has_pd && has_cd) {
        int y1=py<cy?py:cy;
        int y2=(py+ph)>(cy+ch)?(py+ph):(cy+ch);
        sky_invalidate_box(back,211,y1-1,216,y2+1);
    } else if (has_pd) {
        sky_invalidate_box(back,211,py-1,216,py+ph+1);
    } else if (has_cd) {
        sky_invalidate_box(back,211,cy-1,216,cy+ch+1);
    }
}

static void sky_invalidate_fireflies_delta(lv_obj_t *veil,const int16_t (*pts)[2],
                                           uint32_t prev_phase,uint32_t cur_phase,int strength)
{
    if (!veil || strength<=0) return;
    for(int i=0;i<5;i++) {
        int px=0,py=0,pr=0,popa=0;
        int cx=0,cy=0,cr=0,copa=0;
        bool has_p=sky_firefly_state(pts,i,prev_phase,strength,&px,&py,&pr,&popa);
        bool has_c=sky_firefly_state(pts,i,cur_phase,strength,&cx,&cy,&cr,&copa);
        if (!has_p && !has_c) continue;
        if (has_p && has_c) {
            int r=pr>cr?pr:cr;
            int x1=(px<cx?px:cx)-r-1, x2=(px>cx?px:cx)+r+1;
            int y1=(py<cy?py:cy)-r-1, y2=(py>cy?py:cy)+r+1;
            sky_invalidate_box(veil,x1,y1,x2,y2);
        } else if (has_p) {
            sky_invalidate_box(veil,px-pr-1,py-pr-1,px+pr+1,py+pr+1);
        } else {
            sky_invalidate_box(veil,cx-cr-1,cy-cr-1,cx+cr+1,cy+cr+1);
        }
    }
}

static void sky_update(chick_sky_t *s,int minute,chick_weather_t weather,uint32_t now,bool splash,bool snap)
{
    bool night=minute<420 || minute>=1380;
    int step=snap?255:6;
    int cloud=sky_toward(s->cloud,weather==SKY_RAIN?235:weather==SKY_CLOUD?141:0,step);
    int rain=sky_toward(s->shower,weather==SKY_RAIN?255:0,step);
    int wet=sky_toward(s->wet,weather==SKY_AFTER?255:weather==SKY_RAIN?143:0,step);
    uint32_t prev_phase=s->phase;
    uint32_t cur_phase=now/100u;

    chick_light_t prev_light=chick_light(s->minute);
    chick_light_t cur_light=chick_light(minute);
    bool night_changed=s->night!=(int)night;
    bool light_changed=!night && (prev_light.dark!=cur_light.dark || prev_light.warmth!=cur_light.warmth);
    bool weather_changed=!night && (s->cloud!=cloud || s->shower!=rain || s->wet!=wet);
    bool sun_changed=false;
    if (!night && !light_changed && !weather_changed && !night_changed && !snap) {
        int px,py,pg, cx,cy,cg;
        sky_sun_params(s->minute,prev_light.dark,prev_light.warmth,255-s->cloud,&px,&py,&pg);
        sky_sun_params(minute,cur_light.dark,cur_light.warmth,255-cloud,&cx,&cy,&cg);
        sun_changed=(px!=cx || py!=cy || pg!=cg);
    }
    bool splash_toggled=(s->splashing!=splash);
    bool repaint_back=snap || night_changed || light_changed || weather_changed || sun_changed;
    bool repaint_veil=snap || night_changed || light_changed || weather_changed;
    bool fireflies=night || (cur_light.dark>=110 && rain<40);
    bool moving=(rain || splash || fireflies) && s->has_phase && cur_phase!=prev_phase;

    s->minute=minute; s->night=night; s->cloud=cloud; s->shower=rain;
    s->wet=wet; s->phase=cur_phase; s->splashing=splash; s->has_phase=true;

    if (s->back) {
        if (night_changed || snap) lv_obj_set_hidden(s->back, night);
        if (!night) {
            if (repaint_back) lv_obj_invalidate(s->back);
            else if (moving && rain) sky_invalidate_rain_delta(s->back,prev_phase,cur_phase,wet,rain);
        }
    }
    if(s->veil) {
        if(repaint_veil) {
            lv_obj_invalidate(s->veil);
        } else {
            /* Partial dirty-rect redraw: avoid full 410x502 screen composition for small effects. */
            if(!night && (splash_toggled || (moving && splash))) {
                sky_invalidate_box(s->veil,POOL_X-58,POOL_Y-28,POOL_X+58,POOL_Y+19);
            }
            if(moving && fireflies) {
                const int16_t (*pts)[2]=night ? sky_coop_fireflies : sky_meadow_fireflies;
                int strength=night ? 235 : (cur_light.dark-110)*220/145;
                if (strength>220 && !night) strength=220;
                sky_invalidate_fireflies_delta(s->veil,pts,prev_phase,cur_phase,strength);
            }
        }
    }
}
