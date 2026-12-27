// macOS offline vector renderer. Coordinates match the CHIK walk_right canvas.
#include <CoreGraphics/CoreGraphics.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static CGContextRef c;
static void color(int rgb, double alpha) {
    CGContextSetRGBFillColor(c,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,alpha);
}
static void oval(double x,double y,double w,double h,int rgb) {
    color(rgb,1);
    CGContextFillEllipseInRect(c,CGRectMake(x-w,y-h,2*w,2*h));
}
static void move(double x,double y) { CGContextMoveToPoint(c,x,y); }
static void curve(double a,double b,double d,double e,double x,double y) {
    CGContextAddCurveToPoint(c,a,b,d,e,x,y);
}
static void fill(int rgb) {
    color(rgb,1);
    CGContextDrawPath(c,kCGPathFillStroke);
}
// Side poses share the same foot line, wing root and neutral endpoints.
static void bill(void) {
    move(55,-9);curve(60,-11,72,-5,72,0);
    curve(64,2,59,2,55,1);curve(54,-2,54,-6,55,-9);fill(0xff992e);
    move(55,2);curve(59,3,66,2,72,1);
    curve(65,13,55,14,55,2);fill(0xea721b);
}

static double lerp(double a, double b, double t) { return a + (b - a) * t; }

// Unified 3/4 (45-degree) two-eye face renderer with continuous beak morph from exact bill() at u=0.
static void draw_34_face(double u, double blink, double dip, double sweep) {
    double near = 173 - 78 * u - 3 * sweep;
    double far  = 189 - 36 * u - 3 * sweep;
    double ey   = 136 + 11 * dip + 2 * sweep;
    double reveal = fmin(1.0, fmax(0.0, (u - 0.18) * 2.4));

    CGContextSaveGState(c);
    if (dip > 0.001) {
        CGContextTranslateCTM(c, 132, 146);
        CGContextRotateCTM(c, 0.22 * dip);
        CGContextTranslateCTM(c, -132, -146);
    }

    for (int i = 0; i < 2; i++) {
        double r = i ? reveal : 1.0;
        if (r <= 0.01) continue;
        double x = i ? far : near;
        double rx = (i ? (5.6 + 2.4 * u) : (7.0 + 0.9 * u)) * r;
        double ry = (i ? (8.6 + 0.9 * u) : 9.5);
        oval(i ? x + 10 * u : x - 13, ey + 15, 8.8 * r, 6.8, 0xffac83);
        if (blink > 0.32) {
            oval(x, ey, rx, ry * blink, 0x371709);
            if (blink > 0.55) oval(x + 2 * r, ey - 4 * blink, 2.0 * r, 2.0 * blink, 0xfff9e9);
        } else {
            CGContextSetLineWidth(c, 2.1);
            color(0x371709, 1);
            double w = rx * 1.05;
            move(x - w, ey + 1);
            curve(x - w * 0.4, ey - 4.5, x + w * 0.4, ey - 4.5, x + w, ey + 1);
            CGContextStrokePath(c);
        }
        CGContextSetLineWidth(c, 1.7 * r);
        color(0x9a5b13, 1);
        move(x - 8 * r, ey - 22);
        curve(x - 5 * r, ey - 27, x + r, ey - 27, x + 5 * r, ey - 23);
        CGContextStrokePath(c);
    }

    double bx_shift = -77.0 * u - 4.0 * sweep;
    double by_shift = 14.0 * dip + 3.0 * sweep;
    double l  = 184.0 + bx_shift + 5.0 * u;
    double r  = 201.0 + bx_shift + 12.0 * u;
    double my = 143.0 + by_shift;

    CGContextSetRGBStrokeColor(c, .92, .56, .08, 1);
    CGContextSetLineWidth(c, 0.75);

    double u_y0 = lerp(my - 9.0,  my,       u);
    move(l, u_y0);
    curve(lerp(l + 5.0, l + 6.0, u), lerp(my - 11.0, my - 9.0, u),
          lerp(r,       r - 6.0, u), lerp(my - 5.0,  my - 9.0, u), r, my);
    curve(lerp(l + 9.0, r - 5.0, u), lerp(my + 2.0,  my + 1.5, u),
          lerp(l + 4.0, l + 5.0, u), lerp(my + 2.0,  my + 1.5, u), l, lerp(my + 1.0, my, u));
    if (u < 0.99) curve(l - (1.0 - u), my - 2.0 * (1.0 - u), l - (1.0 - u), my - 6.0 * (1.0 - u), l, u_y0);
    fill(0xff992e);

    double d_y0 = lerp(my + 2.0, my + 0.8, u);
    move(l, d_y0);
    curve(lerp(l + 4.0, l + 5.0, u), lerp(my + 3.0, my + 1.2, u),
          lerp(r - 6.0, r - 5.0, u), lerp(my + 2.0, my + 1.2, u), r, lerp(my + 1.0, my + 0.8, u));
    curve(lerp(r - 7.0, r - 5.0, u), lerp(my + 13.0, my + 10.5 + 2.5 * dip, u),
          lerp(l,       l + 5.0, u), lerp(my + 14.0, my + 11.5 + 2.0 * dip, u), l, d_y0);
    fill(0xea721b);

    if (u > 0.15) {
        color(0xffc867, fmin(1.0, (u - 0.15) * 1.4));
        CGContextFillEllipseInRect(c, CGRectMake((l + r) * 0.5 - 2.0, my - 5.0, 4.0, 2.2));
    }
    CGContextRestoreGState(c);
}

// 45-degree two-eye preening: head dips softly as a whole toward the slightly
// extended wing tip while both eyes close into happy arcs.
static void preen_face(double turn, double lift, double press, double sweep, double blink) {
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, 108 + 18 * lift + 3 * sweep, 182 + 4 * lift + 2 * press);
    CGContextRotateCTM(c, -0.18 * lift + 0.06 * press);
    CGContextScaleCTM(c, 1.0 + 0.10 * lift, 1.0 + 0.05 * lift);
    move(13,-13);curve(-3,-24,-18,-21,-13,-7);
    curve(-26,-7,-21,13,-13,10);curve(-12,28,15,21,20,-1);fill(0xffd64a);
    move(-13,10);curve(-9,10,-5,8,-2,6);CGContextStrokePath(c);
    CGContextRestoreGState(c);

    double u = 0.56 * turn;
    double dip = 0.85 * turn + 0.35 * press;
    draw_34_face(u, blink, dip, sweep);
}

// 0 = profile, 1 = front. The far eye is revealed at the silhouette.
static double front, settle;
static double anim_sq, anim_hop, anim_tail, anim_wing, anim_hdy;
static void turn_face(double u, double blink) {
    draw_34_face(u, blink, 0.0, 0.0);
}
static void pose(double t,double blink,double gaze,double rake,double groom,double flap,double lift,double press,double sweep) {
    const int yellow=0xffd64a;
    CGContextSetRGBStrokeColor(c,.92,.56,.08,1);
    CGContextSetLineWidth(c,.75);
    double sh_scale = fmax(0.75, 1.0 - anim_hop * 0.018 + anim_sq * 0.6);
    double sh_w = (87 + 21 * front) * sh_scale;
    double sh_cx = (82 - 11 * front) + (87 + 21 * front) * 0.5;
    color(0, 0.31 * fmax(0.55, 1.0 - anim_hop * 0.025));
    CGContextFillEllipseInRect(c, CGRectMake(sh_cx - sh_w * 0.5, 252, sh_w, 9));
    // Ground contact is invariant, legs shorten as the body bends.
    double foot_lift = anim_hop > 2.2 ? (anim_hop - 2.2) * 0.65 : 0.0;
    for(int i=0;i<2;i++) {
        int x=109+25*i;
        CGContextSaveGState(c);
        if(front>0) {
            double step=i ? fmax(0,2*front-1) : fmin(1,2*front);
            CGContextTranslateCTM(c,(i?20:-15)*step,-4*sin(M_PI*step));
        }
        if (foot_lift > 0.01) {
            CGContextTranslateCTM(c, 0, -foot_lift);
            CGContextTranslateCTM(c, x, 240);
            CGContextRotateCTM(c, (i ? 0.10 : 0.16) * fmin(1.0, foot_lift / 6.0));
            CGContextTranslateCTM(c, -x, -240);
        }
        if (i && rake>0) {
            CGContextTranslateCTM(c,x,228);
            CGContextRotateCTM(c,-.72*sin(2*M_PI*rake)*sin(M_PI*rake));
            CGContextTranslateCTM(c,-x,-228-8*sin(M_PI*rake)*sin(M_PI*rake)*(1-rake));
        }
        move(x-4,245);curve(x-15,246,x-15,255,x-5,255);
        curve(x+3,255,x+19,257,x+14,250);
        curve(x+12,247,x+6,249,x+5,244);
        curve(x+3,240,x+6,232,x+5,226);
        curve(x-7,225,x-2,238,x-4,245);
        fill(i?0xf57b22:0xdb671d);
        CGContextRestoreGState(c);
    }
    if (settle>0) CGContextTranslateCTM(c,0,18*settle);
    CGContextSaveGState(c);
    if (fabs(anim_sq) > 1e-4 || fabs(anim_hop) > 1e-4) {
        double sx = 1.0 + anim_sq, sy = 1.0 / sx;
        double piv_x = 124.0 + 115.0 * fmax(0.0, t);
        CGContextTranslateCTM(c, piv_x, 248 - anim_hop);
        CGContextScaleCTM(c, sx, sy);
        CGContextTranslateCTM(c, -piv_x, -248);
    }
    CGContextSaveGState(c);
    if(front>0) {
        for(int side=-1;side<=1;side+=2)
            oval(124+side*(51+12*front),191,11,21,0xffc33c);
    }
    CGContextTranslateCTM(c,124,180+5*t);
    CGContextScaleCTM(c,1+.05*front,1+.06*front);
    CGContextRotateCTM(c,.43*t);
    CGContextTranslateCTM(c,-124,-180);
    CGContextSaveGState(c);
    CGContextTranslateCTM(c,31*front,0);
    if (fabs(anim_tail) > 1e-4) {
        CGContextTranslateCTM(c, 72, 176);
        CGContextRotateCTM(c, anim_tail);
        CGContextTranslateCTM(c, -72, -176);
    }
    move(72,187);curve(48,193,46,166,60,172);
    curve(45,163,62,150,73,165);fill(yellow);
    CGContextRestoreGState(c);
    oval(125,181,65,54,0xeaa12d);
    oval(125,181,64.2,53.2,0xffc643);
    oval(126,176,63.5,52,0xffd04a);
    oval(127,171,62,48,yellow);
    CGContextRestoreGState(c);
    // Neck and head follow a forward arc. At full extension the bill reaches y=255.
    double x=129+46*t+6*sin(M_PI*t)-4*groom-2*sweep, y=143+47*t+8*groom+5*press+anim_hdy;
    x-=5*front;
    double tilt=1.25*t+gaze+.34*groom+.08*press;
    CGContextSaveGState(c);
    CGContextTranslateCTM(c,x,y);
    CGContextRotateCTM(c,tilt);
    CGContextScaleCTM(c,1-.075*t,1-.092*t);
    move(-55,25);curve(-69,-20,-42,-51,-15,-57);
    curve(-18,-69,-5,-72,1,-67);curve(-9,-83,18,-85,23,-57);
    curve(61,-43,68,9,43,34);curve(18,58,-41,62,-55,25);
    color(yellow,1); CGContextFillPath(c);
    move(-59,0);curve(-59,-32,-39,-52,-15,-57);
    curve(-18,-69,-5,-72,1,-67);curve(-9,-83,18,-85,23,-57);
    curve(51,-47,62,-17,57,4);CGContextStrokePath(c);
    CGContextRestoreGState(c);
    // Blend the two masses with a smooth dorsal arc when extending forward.
    double neck_ext = fmax(0.0, t);
    move(64,174);curve(69,140-13*neck_ext,x-52,y-35-3*neck_ext,x-31,y-32);
    curve(x-8,y-42,x+32,y-19,x+38,y+12);
    curve(x+36,y+42,84,241,64,178);color(yellow,1);CGContextFillPath(c);
    CGContextSaveGState(c);
    CGContextTranslateCTM(c,x,y);
    CGContextRotateCTM(c,tilt);
    CGContextScaleCTM(c,1-.075*t,1-.092*t);
    if (lift>0 || groom>0) {
        CGContextRestoreGState(c);
        preen_face(groom,lift,press,sweep,blink);
        CGContextRestoreGState(c);
        return;
    }
    if (front>0) {
        CGContextRestoreGState(c);
        turn_face(front, blink);
        if (front>=1) { CGContextRestoreGState(c); return; }
        CGContextSaveGState(c);
        CGContextTranslateCTM(c,110-49*front,179+12*front);
        CGContextRotateCTM(c,.8*front);
        CGContextScaleCTM(c,1-.74*front,1-.23*front);
    } else {
        oval(31,8,9,7,0xffac83);
        oval(44,-7,7,9.5*blink,0x371709);
        if(blink>.55) oval(46,-11,2,2,0xfff9e9);
        CGContextSetLineWidth(c,1.8);
        move(35,-29);curve(38,-34,44,-34,48,-31);CGContextStrokePath(c);
        bill();
        CGContextRestoreGState(c);
        CGContextSaveGState(c);
        double w_flap = flap + anim_wing;
        CGContextTranslateCTM(c,110-4*t,179-5*t-10*w_flap);
        CGContextRotateCTM(c,.54*t+1.36*w_flap);
        CGContextScaleCTM(c,1+.64*w_flap,1+.18*w_flap);
    }
    move(13,-13);curve(-3,-24,-18,-21,-13,-7);
    curve(-26,-7,-21,13,-13,10);curve(-12,28,15,21,20,-1);fill(yellow);
    move(-13,10);curve(-9,10,-5,8,-2,6);CGContextStrokePath(c);
    CGContextRestoreGState(c);
    CGContextRestoreGState(c);
}

static double ease(double x) {
    if(x<=0) return 0;
    if(x>=1) return 1;
    return x*x*(3-2*x);
}
static double ease_out(double x) {
    if(x<=0) return 0;
    if(x>=1) return 1;
    double inv = 1.0 - x;
    return 1.0 - inv*inv*inv;
}
static double ease_in(double x) {
    if(x<=0) return 0;
    if(x>=1) return 1;
    return x*x*x;
}
static double bell_fast_in(double f, double s, double p, double e) {
    if (f <= s || f >= e) return 0.0;
    if (f <= p) return ease_in((f - s) / (p - s));
    return 1.0 - ease_out((f - p) / (e - p));
}
static double bell_snappy(double f, double s, double p, double e) {
    if (f <= s || f >= e) return 0.0;
    if (f <= p) return ease_out((f - s) / (p - s));
    return 1.0 - ease((f - p) / (e - p));
}
static double peck_t_raw(double f) {
    if (f <= 0) return 0.0;
    if (f < 7)  return -0.055 * bell_snappy(f, 0, 4.5, 7);
    if (f < 14) return ease_in((f - 7) / 7.0);
    if (f <= 15.5) return 1.0;
    if (f < 21.5) return 1.0 - 0.52 * ease_out((f - 15.5) / 6.0);
    if (f < 23) return 0.48 + 0.04 * ease((f - 21.5) / 1.5);
    if (f < 26) return 0.52 + 0.48 * ease_in((f - 23) / 3.0);
    if (f <= 27.2) return 1.0;
    if (f < 36) return 1.0 - 1.06 * ease_out((f - 27.2) / 8.8);
    if (f < 42) return -0.06 * (1.0 - ease((f - 36) / 6.0));
    return 0.0;
}
static double flutter_hop_raw(double i) {
    if (i <= 3 || i >= 26) return 0.0;
    double env = bell_snappy(i, 3, 12, 25.5);
    double pulse = 0.72 + 0.28 * sin((i - 4.0) * 0.78);
    return 4.0 * env * pulse;
}
static double doze_drop_raw(double i) {
    if (i <= 0 || i >= 53) return 0.0;
    double n1 = 0.24 * bell_fast_in(i, 1, 14, 21);
    double n2 = 0.50 * bell_fast_in(i, 18, 38.5, 42);
    double ov = -0.04 * bell_snappy(i, 40.5, 43.5, 51);
    return n1 + n2 + ov;
}
static double arc(int frame,int start,int peak,int end) {
    return ease((frame-start)/(double)(peak-start))*ease((end-frame)/(double)(end-peak));
}
// The butterfly crosses the gaze line and hovers briefly near gaze apex before flying on.
static void butterfly(int i) {
    double size=ease(i/5.)*ease((39-i)/6.);
    if(size<=0) return;
    double u = i - 2.4 * arc(i, 12, 19, 27);
    CGContextSaveGState(c);
    CGContextTranslateCTM(c,220-12*sin(u*.17),94+1.5*u-17*sin(u*.15));
    CGContextRotateCTM(c,.28*cos(u*.26));
    CGContextScaleCTM(c,size*(.68+.32*cos(i*1.42)),size);
    for(int side=-1;side<=1;side+=2) {
        oval(side*5,-3,5,6,0xef7c1e);
        oval(side*5,-4,3.6,4.5,0xffcc47);
        oval(side*4,3,3.8,3.6,0xf99132);
        oval(side*6,-5,1.5,1.5,0xfff6cd);
    }
    oval(0,0,1.4,5,0x63351a);
    CGContextRestoreGState(c);
}
// Quantize premultiplied pixels against the real walking palette.
static unsigned char palette[128][3];
static int colors[128][4];
static int nearest(const unsigned char *p) {
    if (!p[3]) return 0;
    int best=1000000, index=0;
    for(int k=0;k<128;k++) {
        int d=0;
        for(int j=0;j<4;j++) {
            int delta=p[j]-colors[k][j];
            d+=delta*delta;
        }
        if(d<best) { best=d; index=k; }
    }
    return index;
}
int main(void) {
    if(fread(palette,3,128,stdin)!=128) return 2;
    for(int k=0;k<128;k++) {
        int z=palette[k][0]+256*palette[k][1], a=palette[k][2];
        colors[k][0]=(z>>11)*a/31;
        colors[k][1]=((z>>5)&63)*a/63;
        colors[k][2]=(z&31)*a/31;
        colors[k][3]=a;
    }
    static unsigned char rgba[248*279*4];
    CGColorSpaceRef space=CGColorSpaceCreateDeviceRGB();
    c=CGBitmapContextCreate(rgba,248,279,8,248*4,space,kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
    if(!c) return 1;
    CGContextTranslateCTM(c,0,279);
    CGContextScaleCTM(c,1,-1);
    // Segment lengths in pack_peck.py. Never rescale a complete raster frame.
    for(int f=0;f<366;f++) {
        CGContextClearRect(c,CGRectMake(0,0,248,279));
        anim_sq = anim_hop = anim_tail = anim_wing = anim_hdy = 0.0;
        if(f<45) {
            front=0;
            double t = peck_t_raw(f);
            double t_lag = peck_t_raw(f - 2.5);
            double vel = peck_t_raw(f + 0.5) - peck_t_raw(f - 0.5);
            anim_sq = 0.045 * bell_snappy(f, 1, 5, 8)
                    + 0.068 * bell_snappy(f, 13, 15, 19)
                    + 0.052 * bell_snappy(f, 25, 27, 30.5)
                    - 0.032 * bell_snappy(f, 29, 32, 36);
            if (f == 0 || f >= 43) { t = 0; anim_sq = 0; }
            anim_tail = (f == 0 || f >= 43) ? 0.0 : (-0.28 * (t_lag - t) + 0.14 * t_lag);
            anim_wing = (f == 0 || f >= 43) ? 0.0 : fmax(-0.08, 0.22 * bell_snappy(f, 11, 15, 20)
                                                              + 0.16 * bell_snappy(f, 24, 27, 32) - 0.06 * vel);
            double gaze = (f == 0 || f >= 43) ? 0.0 : (-0.10 * bell_snappy(f, 1, 5, 8)
                                                      - 0.08 * bell_snappy(f, 33, 36.5, 41));
            pose(fmax(-0.06, t), f==36?.10:abs(f-36)==1?.52:1, gaze, 0,0,0,0,0,0);
        } else if(f<85) {
            int i=f-45;
            front=0.54*ease(i/6.)*ease((39-i)/6.);
            double gaze = -0.24 * arc(i, 0, 10, 30) + 0.14 * arc(i, 24, 32, 39);
            anim_sq = -0.022 * arc(i, 4, 16, 28) + 0.020 * arc(i, 26, 33, 39);
            anim_tail = 0.14 * arc(i, 6, 18, 30);
            if (i == 0 || i == 39) { front = gaze = anim_sq = anim_tail = 0; }
            pose(0, 1.0 - 0.92 * arc(i, 19, 21, 23), gaze, 0,0,0,0,0,0);
            butterfly(i);
        } else if(f<115) {
            front=0;
            int i=f-85;
            double phase = (i >= 4 && i < 24) ? ((i - 4) % 10) / 10.0 : 0.0;
            double kick_impulse = bell_snappy(i, 5, 8.5, 13) + bell_snappy(i, 15, 18.5, 23);
            double kick_lag     = bell_snappy(i - 2.0, 5, 8.5, 13) + bell_snappy(i - 2.0, 15, 18.5, 23);
            double t = 0.16 * arc(i, 0, 13, 29) + 0.06 * kick_impulse;
            anim_sq = 0.045 * kick_impulse;
            anim_wing = 0.22 * kick_impulse;
            anim_tail = -0.24 * kick_lag;
            double gaze = 0.07 * sin(2 * M_PI * phase);
            if (i == 0 || i == 29) { phase = t = anim_sq = anim_wing = anim_tail = gaze = 0; }
            pose(t, 1.0, gaze, phase, 0,0,0,0,0);
        } else if(f<180) {
            front=0;
            int i=f-115;
            double lift=ease(i/10.)*ease((59-i)/11.);
            double turn=ease((i-4)/11.)*ease((54-i)/11.);
            double press=arc(i,14,19,26)+arc(i,28,33,43);
            double sweep=arc(i,18,24,30)+arc(i,32,40,47);
            double shut=fmax(turn, press);
            anim_sq = 0.025 * press;
            anim_tail = -0.10 * sweep;
            if (i == 0 || i == 64) { lift = turn = press = sweep = shut = anim_sq = anim_tail = 0; }
            pose(0,1-.90*shut,0,0,turn,0,lift,press,sweep);
        } else if(f<235) {
            front=0;
            int i=f-180;
            double drop = doze_drop_raw(i);
            double drop_lag = doze_drop_raw(i - 2.5);
            double lid = arc(i, 1, 12, 20) + ease((i - 19) / 9.0) * ease((40.5 - i) / 2.2);
            double jolt = bell_snappy(i, 38.5, 41.5, 47.5);
            anim_sq = 0.048 * bell_fast_in(i, 20, 38, 41) - 0.036 * jolt + 0.045 * bell_snappy(i, 45.5, 48.5, 53);
            anim_hop = 2.6 * jolt;
            anim_wing = 0.34 * jolt;
            anim_tail = (i == 0 || i >= 53) ? 0.0 : (-0.30 * (drop_lag - drop) - 0.18 * jolt);
            double gaze = (i == 0 || i >= 53) ? 0.0 : (-0.28 * bell_snappy(i, 39, 42.5, 52));
            if (i == 0 || i == 54) { drop = 0; anim_sq = anim_hop = anim_wing = anim_tail = gaze = lid = 0; }
            pose(drop, 1.0 - 0.93 * fmin(1.0, fmax(0.0, lid)), gaze, 0,0,0,0,0,0);
        } else if(f<265) {
            front=0;
            int i=f-235;
            double flap = bell_snappy(i, 2, 5.5, 10) + 1.08 * bell_snappy(i, 9, 13, 18) + 0.92 * bell_snappy(i, 17, 20.5, 25.5);
            double hop = flutter_hop_raw(i), hop_lag = flutter_hop_raw(i - 2.2);
            anim_sq = 0.075 * bell_snappy(i, 0, 2.5, 5.5) - 0.020 * (hop / 4.0) + 0.068 * bell_snappy(i, 22.5, 25.5, 29);
            anim_hop = hop;
            anim_tail = (i == 0 || i == 29) ? 0.0 : (0.26 * (hop_lag - hop) / 4.0 - 0.16 * (hop_lag / 4.0));
            anim_hdy = -0.5 * flap;
            double gaze = (i == 0 || i == 29) ? 0.0 : (0.06 * bell_snappy(i, 0, 2.5, 5) - 0.18 * flap);
            if (i == 0 || i == 29) { flap = anim_hop = anim_sq = anim_tail = anim_hdy = gaze = 0; }
            pose(0, 1.0 - 0.88 * arc(i, 20, 23, 26), gaze, 0,0, flap, 0,0,0);
        } else if(f<274) {
            int i=f-265;
            front=ease(i/8.);
            double mid = arc(i, 0, 4, 8);
            anim_sq = 0.045 * mid;
            anim_tail = -0.20 * mid;
            if (i == 0 || i == 8) anim_sq = anim_tail = 0;
            pose(0,1,0,0,0,0,0,0,0);
        } else if(f<350) {
            int i=f-274;
            front=0.52*ease(i/6.)*ease((75-i)/6.);
            anim_sq = 0.015 * sin(2.0 * M_PI * i / 75.0) * ease(i / 8.0) * ease((75 - i) / 8.0);
            double gaze = -0.055 * arc(i, 10, 28, 52);
            if (i == 0 || i == 75) front = anim_sq = gaze = 0;
            pose(0,1-.9*arc(i,32,35,38),gaze,0,0,0,0,0,0);
        } else {
            // Keep feet and shadow planted. Reuse this descent backwards to rise.
            front=0;
            CGContextSaveGState(c);
            settle=ease((f-350)/8.);
            anim_sq = (f < 359) ? 0.055 * arc(f - 350, 2, 6, 8) : 0.0;
            pose(0,1-.9*arc(f,359,362,365),-.07*settle,0,0,0,0,0,0);
            CGContextRestoreGState(c);
        }
        for(int y=56;y<264;y++) for(int x=40;x<244;x++)
            putchar(nearest(rgba+4*(y*248+x)));
    }
    CGContextRelease(c);
    CGColorSpaceRelease(space);
}
