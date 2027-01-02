#pragma once
/* Pure C procedural bio-acoustic synthesizer for chick interaction SFX.
 * Zero heap allocation, zero OS dependencies: runs identically on ESP32-S3
 * (I2S -> ES8311) and macOS simulator (SDL2 Audio). */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CHICK_SFX_SAMPLE_RATE 22050u

typedef enum {
    CHICK_SFX_NONE = 0,
    CHICK_SFX_CHIRP,           /* Single tap on chick: 1-2 bright cute peeps */
    CHICK_SFX_CHIRP_HURRY,     /* Extra tap while reacting: quick high peep */
    CHICK_SFX_SOOTHE,          /* Long-press pet/soothe: soft warm purr-coo */
    CHICK_SFX_ANGRY,           /* 4-tap angry: rapid fussy triple peep-huff */
    CHICK_SFX_CALL,            /* Tap empty / summon butterfly: eager short "peep!" */
    CHICK_SFX_SURPRISE,        /* Wake from doze/sleep: startled upward chirp */
    CHICK_SFX_POUNCE,          /* Catch mini-game pounce: airy wing-flutter whoosh */
    CHICK_SFX_CATCH_HIT,       /* Catch hit (param = combo 1..5): rising chime + peep */
    CHICK_SFX_CATCH_MISS,      /* Catch miss: gentle downward curious sigh-chirp */
    CHICK_SFX_CATCH_CELEBRATE, /* 5-combo full stars: bright 3-note fanfare + double peep */
    CHICK_SFX_CATCH_PERFECT,   /* Perfect catch: combo chime + dual crisp high sparkle */
    CHICK_SFX_CATCH_STUNG,     /* Bee/wasp sting: low buzz-thud */
    CHICK_SFX_TEST_TONE,       /* Settings audition: deterministic friendly double chirp */
    CHICK_SFX_BATTLE_PARRY,    /* Guard clang */
    CHICK_SFX_BATTLE_PERFECT,  /* Perfect parry chime */
    CHICK_SFX_BATTLE_HIT,      /* Chick hurt */
    CHICK_SFX_BATTLE_DANGER,   /* Red unblockable warning */
    CHICK_SFX_BATTLE_STAGGER,  /* Posture break */
    CHICK_SFX_BATTLE_EVOLVE,   /* Stage 1 -> 2 burst */
    CHICK_SFX_BATTLE_QTE,      /* Ultimate QTE tick */
    CHICK_SFX_BATTLE_HEAL,     /* Stagger meditate heal */
    CHICK_SFX_BATTLE_DODGE,    /* Left evade whoosh */
    CHICK_SFX_COUNT
} chick_sfx_id_t;

typedef struct {
    uint32_t start_sample;
    uint32_t len_samples;
    float f0_hz;
    float f_peak_hz;
    float f1_hz;
    float peak_pos;     /* 0..1 normalized position of pitch apex */
    float amp;          /* 0..1 relative note amplitude */
    float h2_mix;       /* 2nd harmonic warmth (0..0.35) */
    float h3_mix;       /* 3rd harmonic sparkle (0..0.15) */
    float vib_hz;       /* gentle vibrato/tremolo rate (Hz) */
    float vib_depth;    /* frequency/amplitude modulation depth (0..1) */
    float noise_amp;    /* breath/flutter noise component (0..1) */
    uint8_t mode;       /* 0=avian chirp, 1=soft coo/purr, 2=bell chime, 3=wing whoosh */
} chick_sfx_note_t;

#define CHICK_SFX_MAX_NOTES 8u

typedef struct {
    chick_sfx_id_t id;
    chick_sfx_note_t notes[CHICK_SFX_MAX_NOTES];
    uint8_t note_count;
    uint32_t total_samples;
    uint32_t cursor;
    float phases[CHICK_SFX_MAX_NOTES];
    float noise_lp;
    uint32_t rng;
    bool active;
} chick_sfx_synth_t;

/* Initialize/restart synthesizer for an SFX event. param carries combo (1..5) for CATCH_HIT / CATCH_PERFECT. */
void chick_sfx_start(chick_sfx_synth_t *syn, chick_sfx_id_t id, uint8_t param, uint32_t seed);

/* Render up to max_frames 16-bit signed mono PCM samples at CHICK_SFX_SAMPLE_RATE.
 * volume_pct: 0..100 (perceptual curve, safe anti-clipping headroom).
 * Returns number of frames rendered (0 when finished or inactive). */
size_t chick_sfx_render(chick_sfx_synth_t *syn, int16_t *out, size_t max_frames, uint8_t volume_pct);

/* Stop playback immediately. */
void chick_sfx_stop(chick_sfx_synth_t *syn);

/* True while samples remain to be rendered. */
bool chick_sfx_is_active(const chick_sfx_synth_t *syn);

/* Human-readable name for logs/diagnostics. */
const char *chick_sfx_name(chick_sfx_id_t id);

#ifdef __cplusplus
}
#endif
