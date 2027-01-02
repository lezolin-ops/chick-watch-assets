#include "chick_sfx.h"
#include <math.h>
#include <string.h>

#define SFX_TWO_PI 6.28318530717958647692f
#define SFX_PI     3.14159265358979323846f

enum {
    NOTE_AVIAN = 0,
    NOTE_COO   = 1,
    NOTE_CHIME = 2,
    NOTE_WHOOSH = 3,
};

static uint32_t sfx_rng_next(uint32_t *state)
{
    uint32_t x = *state ? *state : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* Uniform float in [-1.0f, +1.0f] */
static float sfx_rng_signed(uint32_t *state)
{
    return ((float)(sfx_rng_next(state) & 0xFFFFu) / 32767.5f) - 1.0f;
}

static uint32_t ms_to_samples(float ms)
{
    if (ms <= 0.0f) return 0u;
    return (uint32_t)(ms * (float)CHICK_SFX_SAMPLE_RATE / 1000.0f + 0.5f);
}

static void add_note(chick_sfx_synth_t *syn, float start_ms, float len_ms,
                     float f0, float f_peak, float f1, float peak_pos,
                     float amp, float h2, float h3,
                     float vib_hz, float vib_depth, float noise_amp, uint8_t mode)
{
    if (syn->note_count >= CHICK_SFX_MAX_NOTES) return;
    chick_sfx_note_t *n = &syn->notes[syn->note_count++];
    n->start_sample = ms_to_samples(start_ms);
    n->len_samples = ms_to_samples(len_ms);
    if (n->len_samples < 32u) n->len_samples = 32u;
    n->f0_hz = f0;
    n->f_peak_hz = f_peak;
    n->f1_hz = f1;
    n->peak_pos = peak_pos;
    n->amp = amp;
    n->h2_mix = h2;
    n->h3_mix = h3;
    n->vib_hz = vib_hz;
    n->vib_depth = vib_depth;
    n->noise_amp = noise_amp;
    n->mode = mode;

    uint32_t end = n->start_sample + n->len_samples;
    if (end > syn->total_samples) syn->total_samples = end;
}

void chick_sfx_start(chick_sfx_synth_t *syn, chick_sfx_id_t id, uint8_t param, uint32_t seed)
{
    if (!syn) return;
    memset(syn, 0, sizeof(*syn));
    if (id <= CHICK_SFX_NONE || id >= CHICK_SFX_COUNT) return;

    syn->id = id;
    syn->rng = seed ? seed : 0x51A7C3D1u;

    /* Small natural bio-acoustic jitter so repeated taps never feel robotic */
    float p_jit = 1.0f + 0.065f * sfx_rng_signed(&syn->rng);
    float d_jit = 1.0f + 0.09f * sfx_rng_signed(&syn->rng);

    switch (id) {
    case CHICK_SFX_CHIRP: {
        /* 65% cheerful double "ji-ji!", 35% single bright "ji!" */
        bool dbl = (sfx_rng_next(&syn->rng) % 100u) < 65u;
        float base = 2480.0f * p_jit;
        add_note(syn, 0.0f, 76.0f * d_jit,
                 base, base * 1.44f, base * 1.12f, 0.42f,
                 0.90f, 0.16f, 0.03f, 26.0f, 0.014f, 0.05f, NOTE_AVIAN);
        if (dbl) {
            float gap = 52.0f + 16.0f * (0.5f + 0.5f * sfx_rng_signed(&syn->rng));
            float base2 = base * (1.06f + 0.03f * sfx_rng_signed(&syn->rng));
            add_note(syn, 76.0f * d_jit + gap, 84.0f * d_jit,
                     base2, base2 * 1.48f, base2 * 1.18f, 0.46f,
                     0.82f, 0.15f, 0.03f, 28.0f, 0.015f, 0.04f, NOTE_AVIAN);
        }
        break;
    }

    case CHICK_SFX_CHIRP_HURRY: {
        float base = 2850.0f * p_jit;
        add_note(syn, 0.0f, 58.0f * d_jit,
                 base, base * 1.38f, base * 1.24f, 0.52f,
                 0.82f, 0.14f, 0.03f, 30.0f, 0.012f, 0.04f, NOTE_AVIAN);
        break;
    }

    case CHICK_SFX_SOOTHE: {
        /* Warm soft contented purr-coo, noticeably gentler than chirps */
        float base = 760.0f * (1.0f + 0.04f * sfx_rng_signed(&syn->rng));
        add_note(syn, 0.0f, 130.0f,
                 base, base * 1.12f, base * 0.94f, 0.45f,
                 0.55f, 0.22f, 0.0f, 20.0f, 0.28f, 0.02f, NOTE_COO);
        add_note(syn, 165.0f, 145.0f,
                 base * 0.96f, base * 1.08f, base * 0.88f, 0.40f,
                 0.48f, 0.20f, 0.0f, 18.0f, 0.30f, 0.02f, NOTE_COO);
        break;
    }

    case CHICK_SFX_ANGRY: {
        /* Playful ruffled triple "ji-ji-hmph!" with brisk downward inflection */
        float base = 2700.0f * p_jit;
        add_note(syn, 0.0f, 52.0f,
                 base * 1.10f, base * 1.32f, base * 0.90f, 0.30f,
                 0.86f, 0.24f, 0.07f, 46.0f, 0.035f, 0.08f, NOTE_AVIAN);
        add_note(syn, 72.0f, 52.0f,
                 base * 1.16f, base * 1.38f, base * 0.88f, 0.28f,
                 0.90f, 0.26f, 0.08f, 50.0f, 0.040f, 0.08f, NOTE_AVIAN);
        add_note(syn, 148.0f, 102.0f,
                 base * 1.05f, base * 1.12f, base * 0.68f, 0.18f,
                 0.92f, 0.30f, 0.09f, 42.0f, 0.045f, 0.10f, NOTE_AVIAN);
        break;
    }

    case CHICK_SFX_CALL: {
        /* Short eager "coming!" upward peep */
        float base = 2180.0f * p_jit;
        add_note(syn, 0.0f, 64.0f * d_jit,
                 base, base * 1.46f, base * 1.38f, 0.72f,
                 0.78f, 0.14f, 0.02f, 22.0f, 0.010f, 0.04f, NOTE_AVIAN);
        break;
    }

    case CHICK_SFX_SURPRISE: {
        /* Quick startled upward trill */
        float base = 1980.0f * p_jit;
        add_note(syn, 0.0f, 92.0f,
                 base, base * 1.82f, base * 1.56f, 0.64f,
                 0.86f, 0.16f, 0.04f, 38.0f, 0.028f, 0.07f, NOTE_AVIAN);
        break;
    }

    case CHICK_SFX_POUNCE: {
        /* Soft airy wing hop + faint playful upward whoosh */
        add_note(syn, 0.0f, 68.0f,
                 900.0f, 1650.0f, 1300.0f, 0.60f,
                 0.44f, 0.0f, 0.0f, 0.0f, 0.0f, 0.55f, NOTE_WHOOSH);
        break;
    }

    case CHICK_SFX_CATCH_HIT:
    case CHICK_SFX_CATCH_PERFECT: {
        /* Rising music-box sparkle scaled by combo (1..5) semitone steps + happy tiny chirp */
        static const float scale_hz[5] = {1046.5f, 1174.7f, 1318.5f, 1568.0f, 1760.0f};
        static const float combo_pitch[5] = {1.00f, 1.06f, 1.12f, 1.19f, 1.26f};
        unsigned idx = param > 0u ? (unsigned)(param - 1u) : 0u;
        if (idx > 4u) idx = 4u;
        float pitch = combo_pitch[idx];
        float f = scale_hz[idx] * pitch;
        add_note(syn, 0.0f, 95.0f,
                 f, f, f, 0.5f,
                 0.68f, 0.18f, 0.06f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 55.0f, 120.0f,
                 f * 1.5f, f * 1.5f, f * 1.5f, 0.5f,
                 0.62f, 0.14f, 0.05f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        float cbase = (2550.0f + 120.0f * (float)idx) * pitch * (1.0f + 0.03f * sfx_rng_signed(&syn->rng));
        add_note(syn, 35.0f, 68.0f,
                 cbase, cbase * 1.38f, cbase * 1.20f, 0.50f,
                 0.65f, 0.13f, 0.02f, 24.0f, 0.012f, 0.03f, NOTE_AVIAN);
        if (id == CHICK_SFX_CATCH_PERFECT) {
            /* Dual crisp high-pitched chime overlay for bullseye catches */
            add_note(syn, 8.0f, 70.0f,
                     2480.0f * pitch, 2480.0f * pitch, 2480.0f * pitch, 0.5f,
                     0.58f, 0.10f, 0.08f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
            add_note(syn, 42.0f, 86.0f,
                     3120.0f * pitch, 3120.0f * pitch, 3120.0f * pitch, 0.5f,
                     0.54f, 0.08f, 0.07f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        }
        break;
    }

    case CHICK_SFX_CATCH_MISS: {
        /* Soft comical descending "awww?" chirp */
        float base = 2420.0f * p_jit;
        add_note(syn, 0.0f, 108.0f,
                 base, base * 1.06f, base * 0.72f, 0.20f,
                 0.64f, 0.15f, 0.0f, 16.0f, 0.012f, 0.03f, NOTE_AVIAN);
        break;
    }

    case CHICK_SFX_CATCH_CELEBRATE: {
        /* Bright 3-note ascending fanfare (C6-E6-G6-C7) + joyful double peep.
         * Combo-5 pitch lift keeps the 1.26x top of the catch scale. */
        const float pitch = 1.26f;
        add_note(syn, 0.0f,   85.0f, 1046.5f * pitch, 1046.5f * pitch, 1046.5f * pitch, 0.5f, 0.60f, 0.18f, 0.06f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 72.0f,  85.0f, 1318.5f * pitch, 1318.5f * pitch, 1318.5f * pitch, 0.5f, 0.64f, 0.18f, 0.06f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 144.0f, 95.0f, 1568.0f * pitch, 1568.0f * pitch, 1568.0f * pitch, 0.5f, 0.68f, 0.16f, 0.06f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 218.0f, 175.0f, 2093.0f * pitch, 2093.0f * pitch, 2093.0f * pitch, 0.5f, 0.62f, 0.12f, 0.04f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 175.0f, 68.0f, 2650.0f * pitch, 3820.0f * pitch, 3050.0f * pitch, 0.45f, 0.74f, 0.15f, 0.03f, 28.0f, 0.014f, 0.04f, NOTE_AVIAN);
        add_note(syn, 268.0f, 88.0f, 2860.0f * pitch, 4120.0f * pitch, 3360.0f * pitch, 0.48f, 0.78f, 0.15f, 0.03f, 30.0f, 0.015f, 0.04f, NOTE_AVIAN);
        break;
    }

    case CHICK_SFX_CATCH_STUNG: {
        /* Low buzz-thud: noisy sting + dull body impact */
        add_note(syn, 0.0f, 90.0f,
                 210.0f, 260.0f, 150.0f, 0.22f,
                 0.70f, 0.0f, 0.0f, 0.0f, 0.0f, 0.72f, NOTE_WHOOSH);
        add_note(syn, 18.0f, 110.0f,
                 128.0f, 118.0f, 92.0f, 0.18f,
                 0.78f, 0.22f, 0.04f, 0.0f, 0.0f, 0.08f, NOTE_COO);
        break;
    }

    case CHICK_SFX_TEST_TONE: {
        /* Clean, predictable friendly double peep for Settings audition */
        add_note(syn, 0.0f,   76.0f, 2500.0f, 3620.0f, 2820.0f, 0.43f, 0.88f, 0.16f, 0.03f, 26.0f, 0.014f, 0.04f, NOTE_AVIAN);
        add_note(syn, 132.0f, 86.0f, 2680.0f, 3920.0f, 3120.0f, 0.46f, 0.84f, 0.15f, 0.03f, 28.0f, 0.014f, 0.04f, NOTE_AVIAN);
        break;
    }

    case CHICK_SFX_BATTLE_PARRY: {
        add_note(syn, 0.0f, 70.0f, 420.0f, 280.0f, 180.0f, 0.18f, 0.72f, 0.10f, 0.04f, 0.0f, 0.0f, 0.35f, NOTE_WHOOSH);
        add_note(syn, 8.0f, 90.0f, 1480.0f, 980.0f, 720.0f, 0.22f, 0.55f, 0.18f, 0.06f, 0.0f, 0.0f, 0.08f, NOTE_CHIME);
        break;
    }
    case CHICK_SFX_BATTLE_PERFECT: {
        add_note(syn, 0.0f, 80.0f, 1318.5f, 1318.5f, 1318.5f, 0.5f, 0.62f, 0.16f, 0.06f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 50.0f, 110.0f, 1975.5f, 1975.5f, 1975.5f, 0.5f, 0.58f, 0.12f, 0.05f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 20.0f, 70.0f, 2680.0f * p_jit, 3600.0f * p_jit, 3100.0f * p_jit, 0.45f, 0.70f, 0.14f, 0.03f, 26.0f, 0.014f, 0.04f, NOTE_AVIAN);
        break;
    }
    case CHICK_SFX_BATTLE_HIT: {
        add_note(syn, 0.0f, 90.0f, 180.0f, 140.0f, 90.0f, 0.2f, 0.70f, 0.08f, 0.0f, 0.0f, 0.0f, 0.40f, NOTE_WHOOSH);
        add_note(syn, 16.0f, 80.0f, 2100.0f * p_jit, 1600.0f * p_jit, 1200.0f * p_jit, 0.25f, 0.62f, 0.12f, 0.02f, 18.0f, 0.02f, 0.05f, NOTE_AVIAN);
        break;
    }
    case CHICK_SFX_BATTLE_DANGER: {
        add_note(syn, 0.0f, 120.0f, 880.0f, 660.0f, 440.0f, 0.3f, 0.68f, 0.20f, 0.08f, 0.0f, 0.0f, 0.10f, NOTE_CHIME);
        add_note(syn, 90.0f, 140.0f, 660.0f, 520.0f, 330.0f, 0.3f, 0.64f, 0.18f, 0.06f, 0.0f, 0.0f, 0.08f, NOTE_CHIME);
        break;
    }
    case CHICK_SFX_BATTLE_STAGGER: {
        add_note(syn, 0.0f, 70.0f, 520.0f, 380.0f, 240.0f, 0.2f, 0.70f, 0.10f, 0.04f, 0.0f, 0.0f, 0.30f, NOTE_WHOOSH);
        add_note(syn, 40.0f, 160.0f, 784.0f, 784.0f, 784.0f, 0.5f, 0.58f, 0.16f, 0.06f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 110.0f, 180.0f, 1174.7f, 1174.7f, 1174.7f, 0.5f, 0.52f, 0.12f, 0.05f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        break;
    }
    case CHICK_SFX_BATTLE_EVOLVE: {
        add_note(syn, 0.0f, 140.0f, 392.0f, 784.0f, 1174.7f, 0.55f, 0.60f, 0.16f, 0.06f, 0.0f, 0.0f, 0.04f, NOTE_CHIME);
        add_note(syn, 80.0f, 180.0f, 987.8f, 1318.5f, 1568.0f, 0.5f, 0.55f, 0.12f, 0.05f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 40.0f, 90.0f, 2400.0f * p_jit, 3400.0f * p_jit, 3000.0f * p_jit, 0.5f, 0.68f, 0.14f, 0.03f, 26.0f, 0.014f, 0.04f, NOTE_AVIAN);
        break;
    }
    case CHICK_SFX_BATTLE_QTE: {
        add_note(syn, 0.0f, 70.0f, 1568.0f, 1568.0f, 1568.0f, 0.5f, 0.60f, 0.14f, 0.05f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        break;
    }
    case CHICK_SFX_BATTLE_HEAL: {
        add_note(syn, 0.0f, 120.0f, 523.3f, 659.3f, 784.0f, 0.5f, 0.55f, 0.16f, 0.04f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        add_note(syn, 70.0f, 140.0f, 784.0f, 987.8f, 1046.5f, 0.5f, 0.50f, 0.12f, 0.04f, 0.0f, 0.0f, 0.0f, NOTE_CHIME);
        break;
    }
    case CHICK_SFX_BATTLE_DODGE: {
        add_note(syn, 0.0f, 90.0f, 700.0f, 1400.0f, 900.0f, 0.45f, 0.48f, 0.0f, 0.0f, 0.0f, 0.0f, 0.50f, NOTE_WHOOSH);
        break;
    }

    default:
        return;
    }

    /* Append 6 ms silent tail so natural decay always reaches exact zero */
    syn->total_samples += ms_to_samples(6.0f);
    syn->active = (syn->note_count > 0u && syn->total_samples > 0u);
}

static float smoothstep01(float x)
{
    if (x <= 0.0f) return 0.0f;
    if (x >= 1.0f) return 1.0f;
    return x * x * (3.0f - 2.0f * x);
}

static float note_pitch(const chick_sfx_note_t *n, float u)
{
    if (u <= n->peak_pos && n->peak_pos > 0.001f) {
        float t = smoothstep01(u / n->peak_pos);
        return n->f0_hz + (n->f_peak_hz - n->f0_hz) * t;
    }
    float span = 1.0f - n->peak_pos;
    if (span < 0.001f) return n->f1_hz;
    float t = smoothstep01((u - n->peak_pos) / span);
    return n->f_peak_hz + (n->f1_hz - n->f_peak_hz) * t;
}

static float note_envelope(const chick_sfx_note_t *n, float u)
{
    if (n->mode == NOTE_CHIME) {
        /* Crisp 4% attack + smooth bell exponential decay + clean tail fade */
        float att = u < 0.04f ? (u / 0.04f) : 1.0f;
        float dec = expf(-4.4f * u);
        float tail = u > 0.88f ? (1.0f - (u - 0.88f) / 0.12f) : 1.0f;
        return att * dec * tail;
    }
    if (n->mode == NOTE_WHOOSH) {
        return sinf(SFX_PI * u) * sinf(SFX_PI * u);
    }
    if (n->mode == NOTE_COO) {
        float att = u < 0.18f ? smoothstep01(u / 0.18f) : 1.0f;
        float rel = u > 0.72f ? (1.0f - smoothstep01((u - 0.72f) / 0.28f)) : 1.0f;
        return att * rel;
    }
    /* NOTE_AVIAN: quick smooth onset (12%), resonant belly, gentle feathered release (30%) */
    float att = u < 0.12f ? smoothstep01(u / 0.12f) : 1.0f;
    float rel = u > 0.70f ? (1.0f - smoothstep01((u - 0.70f) / 0.30f)) : 1.0f;
    return att * rel;
}

size_t chick_sfx_render(chick_sfx_synth_t *syn, int16_t *out, size_t max_frames, uint8_t volume_pct)
{
    if (!syn || !out || max_frames == 0u || !syn->active) return 0u;
    if (syn->cursor >= syn->total_samples) {
        syn->active = false;
        return 0u;
    }

    /* Perceptual volume curve with safe 0.72 ceiling to keep miniature speaker clean */
    float v = volume_pct > 100u ? 1.0f : ((float)volume_pct / 100.0f);
    float gain = (volume_pct == 0u) ? 0.0f : (0.72f * (0.12f * v + 0.88f * v * v));

    size_t remain = (size_t)(syn->total_samples - syn->cursor);
    size_t nframes = max_frames < remain ? max_frames : remain;
    const float inv_sr = 1.0f / (float)CHICK_SFX_SAMPLE_RATE;

    for (size_t f = 0; f < nframes; ++f) {
        uint32_t pos = syn->cursor++;
        float mix = 0.0f;

        /* Single low-passed white noise source per sample for breath/wing texture */
        float white = sfx_rng_signed(&syn->rng);
        syn->noise_lp += 0.32f * (white - syn->noise_lp);

        for (uint8_t i = 0; i < syn->note_count; ++i) {
            const chick_sfx_note_t *n = &syn->notes[i];
            if (pos < n->start_sample) continue;
            uint32_t local = pos - n->start_sample;
            if (local >= n->len_samples) continue;

            float u = (float)local / (float)n->len_samples;
            float env = note_envelope(n, u);
            float t_sec = (float)local * inv_sr;
            float freq = note_pitch(n, u);

            if (n->vib_hz > 0.0f && n->mode != NOTE_COO) {
                freq *= 1.0f + n->vib_depth * sinf(SFX_TWO_PI * n->vib_hz * t_sec);
            }

            syn->phases[i] += SFX_TWO_PI * freq * inv_sr;
            if (syn->phases[i] >= SFX_TWO_PI) syn->phases[i] -= SFX_TWO_PI;

            float ph = syn->phases[i];
            float sig = 0.0f;

            if (n->mode == NOTE_WHOOSH) {
                /* Band-shaped airy rustle + subtle tonal pitch lift */
                float hp = white - syn->noise_lp;
                sig = 0.28f * sinf(ph) + n->noise_amp * hp;
            } else if (n->mode == NOTE_COO) {
                /* Warm soft purr with gentle amplitude ripple */
                float am = 1.0f - n->vib_depth * (0.5f - 0.5f * cosf(SFX_TWO_PI * n->vib_hz * t_sec));
                sig = (sinf(ph) + n->h2_mix * sinf(2.0f * ph)) * am + n->noise_amp * syn->noise_lp;
            } else {
                /* Avian chirp / music-box chime */
                sig = sinf(ph);
                if (n->h2_mix > 0.0f) sig += n->h2_mix * sinf(2.0f * ph);
                if (n->h3_mix > 0.0f) sig += n->h3_mix * sinf(3.0f * ph);
                if (n->noise_amp > 0.0f && u < 0.25f) {
                    /* Gentle breath transient at syllable onset */
                    sig += n->noise_amp * (1.0f - u * 4.0f) * syn->noise_lp;
                }
            }

            mix += sig * env * n->amp;
        }

        /* Soft cubic saturation prevents hard clipping when notes overlap */
        float y = mix * gain;
        if (y > 0.95f) y = 0.95f;
        else if (y < -0.95f) y = -0.95f;
        else y = y - 0.12f * y * y * y;

        int32_t s16 = (int32_t)(y * 32767.0f);
        if (s16 > 32767) s16 = 32767;
        else if (s16 < -32768) s16 = -32768;
        out[f] = (int16_t)s16;
    }

    if (syn->cursor >= syn->total_samples) {
        syn->active = false;
    }
    return nframes;
}

void chick_sfx_stop(chick_sfx_synth_t *syn)
{
    if (!syn) return;
    syn->active = false;
    syn->cursor = syn->total_samples;
}

bool chick_sfx_is_active(const chick_sfx_synth_t *syn)
{
    return syn && syn->active;
}

const char *chick_sfx_name(chick_sfx_id_t id)
{
    switch (id) {
    case CHICK_SFX_NONE:            return "none";
    case CHICK_SFX_CHIRP:           return "chirp";
    case CHICK_SFX_CHIRP_HURRY:     return "chirp_hurry";
    case CHICK_SFX_SOOTHE:          return "soothe";
    case CHICK_SFX_ANGRY:           return "angry";
    case CHICK_SFX_CALL:            return "call";
    case CHICK_SFX_SURPRISE:        return "surprise";
    case CHICK_SFX_POUNCE:          return "pounce";
    case CHICK_SFX_CATCH_HIT:       return "catch_hit";
    case CHICK_SFX_CATCH_MISS:      return "catch_miss";
    case CHICK_SFX_CATCH_CELEBRATE: return "catch_celebrate";
    case CHICK_SFX_CATCH_PERFECT:   return "catch_perfect";
    case CHICK_SFX_CATCH_STUNG:     return "catch_stung";
    case CHICK_SFX_TEST_TONE:       return "test_tone";
    case CHICK_SFX_BATTLE_PARRY:    return "battle_parry";
    case CHICK_SFX_BATTLE_PERFECT:  return "battle_perfect";
    case CHICK_SFX_BATTLE_HIT:      return "battle_hit";
    case CHICK_SFX_BATTLE_DANGER:   return "battle_danger";
    case CHICK_SFX_BATTLE_STAGGER:  return "battle_stagger";
    case CHICK_SFX_BATTLE_EVOLVE:   return "battle_evolve";
    case CHICK_SFX_BATTLE_QTE:      return "battle_qte";
    case CHICK_SFX_BATTLE_HEAL:     return "battle_heal";
    case CHICK_SFX_BATTLE_DODGE:    return "battle_dodge";
    default:                        return "unknown";
    }
}
