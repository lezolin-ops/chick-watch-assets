#pragma once
#include <stdint.h>

typedef enum { SKY_CLEAR, SKY_CLOUD, SKY_RAIN, SKY_AFTER } chick_weather_t;

/* A local, reproducible forecast. A two-hour block is dry, cloudy or a shower
 * with a lead-in and a drying period. No timers or network while hidden. */
static inline chick_weather_t chick_forecast(unsigned day, unsigned minute)
{
    uint32_t bits = day * 2654435761u + (minute/120u)*2246822519u;
    bits ^= bits >> 16;
    unsigned roll = bits % 10, phase = minute%120;
    if (roll < 5) return SKY_CLEAR;
    if (roll < 8) return phase < 80 ? SKY_CLOUD : SKY_CLEAR;
    if (phase < 22) return SKY_CLOUD;
    if (phase < 48) return SKY_RAIN;
    return phase < 85 ? SKY_AFTER : SKY_CLEAR;
}

static inline int sky_ramp(int m,int a,int b)
{
    return m<=a ? 0 : m>=b ? 255 : (m-a)*255/(b-a);
}

typedef struct { int warmth, dark; } chick_light_t;
static inline chick_light_t chick_light(int minute)
{
    int dawn = 255-sky_ramp(minute,420,540);
    int dusk = sky_ramp(minute,960,1095)-sky_ramp(minute,1095,1200);
    return (chick_light_t){dawn*2/3+dusk,sky_ramp(minute,1080,1215)};
}

#define SHELTER_X 269
#define SHELTER_Y 400
#define POOL_X 154
#define POOL_Y 413
