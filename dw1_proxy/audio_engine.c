/*
 * Demonworld 1 (v1.31) Runtime Audio Engine Upgrade (included by dplayx.c)
 *
 * Features (all controlled via [Audio] in dw1_cheats.ini):
 *   AudioEngineUpgrade=1   - 64-voice stereo software mixer + CRITICAL_SECTION (fixes spinlock @ 0x502358)
 *   WavOverridesAktiv=1    - Loads <game_dir>\sounds\<ID>.wav (RIFF PCM 8/16-bit mono/stereo, any rate)
 *   ErweiterteKanaele=1    - Routes one-shot SFX on ch 0..3 into voice pool 16..63 with voice stealing
 *   VerbessertesStereo=1   - Constant-power stereo panning + clean distance attenuation (fixes 0x47E083/0x49B600)
 *   Ausgabe44kHz=1         - Opens waveOut natively at 44,100 Hz 16-bit stereo (linear resampling)
 *   UnitSlot6BugBeheben=1  - Fixes copy-paste bug @ 0x0043C12E (checks slot 7 before loading slot 6)
 *
 * Dependencies: ZERO extra link libs (no -lwinmm, no -lm).
 * waveOut* symbols are resolved dynamically from winmm.dll at runtime so ogg-winmm is respected.
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

/* ============================================================================
 * Portable Constants & Shared Types (compiled on both Win32 & Linux host tests)
 * ============================================================================ */

#define AE_MAX_VOICES        64
#define AE_LOGIC_CHANNELS    20      /* Original dw1.exe mixer channel count (0x14) */
#define AE_POOL_START        16      /* One-shot SFX pool: voices 16..63 (48 voices) */
#define AE_SPATIAL_SLOTS     4       /* Tracked realtime spatial channels 0..3 */
#define AE_NUM_WAVE_BUFS     4       /* 4 x 512 frames @ 44.1 kHz = 46.4 ms (was 371.5 ms!) */
#define AE_MAX_FRAMES_BUF    2048    /* Matches dw1.exe 0x800 stereo frames cap */
#define AE_DEFAULT_FRAMES    512     /* 11.6 ms/buf @ 44.1 kHz */
#define AE_HASH_CAP          4096    /* Power of 2, handles 1365+ loaded sounds easily */
#define AE_WAV_CACHE_CAP     1536    /* Cached decoded WAV overrides (covers all 1,365 hex_lib sounds) */
#define AE_NEG_CACHE_CAP     2048    /* Negative cache (sound IDs without .wav file) */
#define AE_MAX_WAV_BYTES     (32u * 1024u * 1024u)

/* Fixed-point ADPCM table fallback for host tests (dw1.exe uses 0x4FCF94 & 0x4FCFD4 directly) */
typedef struct {
    const int32_t *index_table;     /* int32_t[16] */
    const int32_t *step_mul_table;  /* int32_t[8][128] flattened */
} ae_adpcm_tables_t;

/* Decoded WAV override stored as signed 16-bit PCM (mono or interleaved stereo) */
typedef struct {
    int32_t  sound_id;
    int32_t  sample_rate;
    int32_t  channels;              /* 1 = mono, 2 = stereo */
    uint32_t num_frames;            /* number of sample frames */
    int16_t *pcm;                   /* num_frames * channels samples */
} ae_wav_data_t;

typedef struct {
    const void *ptr;
    int32_t     sound_id;
    uint8_t     used;
} ae_ptr_entry_t;

typedef struct {
    int32_t    logical_ch;          /* Original channel requested (0..19), or -1 */
    int32_t    sound_id;            /* Tracked sound ID, or -1 if unknown */
    uint8_t    active;              /* 1 = playing, 0 = free */
    uint8_t    is_wav;              /* 1 = WAV override PCM, 0 = Ikarion IMA-ADPCM */
    uint8_t    double_mode;         /* 1 = ADPCM 2x sample-doubling (legacy 11 kHz) */
    uint8_t    loop_flag;           /* 0 = one-shot, 1 = loop, 2 = queued next */
    int32_t    vol_left;            /* 0..256 (8-bit fixed-point) */
    int32_t    vol_right;           /* 0..256 (8-bit fixed-point) */
    uint32_t   start_tick;          /* Monotonic voice age counter for stealing */

    /* ADPCM state (used when is_wav == 0) */
    const uint8_t *adpcm_cur;
    const uint8_t *adpcm_start;
    uint32_t   adpcm_rem;           /* remaining bytes */
    uint32_t   adpcm_len;           /* total bytes for loop */
    int32_t    adpcm_pred;          /* IMA predictor (no per-sample clamp, matches dw1.exe) */
    int32_t    adpcm_step;          /* IMA step index (0..88) */
    int32_t    adpcm_src_rate;      /* source Hz (22050 native or 11025 doubled) */
    int32_t    adpcm_prev_s;        /* previous decoded sample for linear resampler */
    int32_t    adpcm_curr_s;        /* current decoded sample for linear resampler */
    uint32_t   adpcm_phase_fp;      /* 16.16 fractional phase into current sample */
    int32_t    adpcm_has_next;      /* 1 if nibble pair pending */
    uint8_t    adpcm_nibble_low;    /* queued low nibble (0..15) */
    uint8_t    adpcm_has_low;       /* 1 if low nibble of current byte is still pending */

    /* Queued next ADPCM buffer (loop_flag == 2) */
    const uint8_t *next_ptr;
    uint32_t   next_len;

    /* WAV PCM state (used when is_wav == 1) */
    const ae_wav_data_t *wav;
    uint32_t   wav_pos;             /* integer frame index */
    uint32_t   wav_phase_fp;        /* 16.16 fractional phase */

    /* Per-voice spatial metadata (tracks camera panning independently across all 64 voices) */
    uint8_t    spatial_active;
    int32_t    spatial_hex_x;
    int32_t    spatial_hex_y;
    int32_t    spatial_base_l;
    int32_t    spatial_base_r;
} ae_voice_t;

typedef struct {
    int32_t hex_x;
    int32_t hex_y;
    int32_t base_vol_l;
    int32_t base_vol_r;
    int32_t active;
    int32_t loop_flag;
} ae_spatial_slot_t;

/* Constant-power pan table: 0..256 -> gain 0..256 (sin/cos quadrant, built with integer math) */
static int16_t g_ae_pan_lut[257];
static int     g_ae_pan_lut_ready = 0;

/* ============================================================================
 * Portable Pure-C Core Helpers (no CRT math, no Win32 dependencies)
 * ============================================================================ */

static uint32_t ae_isqrt(uint32_t x) {
    uint32_t op = x;
    uint32_t res = 0;
    uint32_t one = 1u << 30;
    while (one > op) one >>= 2;
    while (one != 0) {
        if (op >= res + one) {
            op -= res + one;
            res = (res >> 1) + one;
        } else {
            res >>= 1;
        }
        one >>= 2;
    }
    return res;
}

/*
 * Builds constant-power pan LUT (0..256 -> 0..256) using pure integer math:
 * Approximates sin(pi/2 * t) via Bhaskara-free quadratic-sqrt curve:
 *   sin^2(x) + cos^2(x) = 1 -> exact constant power!
 * For index i in [0..256], angle t = i/256 maps smoothly from 0..pi/2 with
 * midpoint g[128] = 181 (~0.7071 * 256, -3 dB).
 */
static void ae_init_pan_lut(void) {
    if (g_ae_pan_lut_ready) return;
    /* Smooth cubic-like sine approximation normalized so L^2 + R^2 ~= 256^2 */
    for (int i = 0; i <= 256; ++i) {
        /* Use sin^2(pi/2 * t) ~= (3*t^2 - 2*t^3) smoothstep; exact L^2 + R^2 = 1! */
        uint32_t t = (uint32_t)i; /* 0..256 */
        uint32_t t2 = t * t;      /* 0..65536 */
        /* smoothstep(t) = (3*256 - 2*t) * t^2 / 256^2  in range [0..65536] */
        uint32_t s2 = ((768u - 2u * t) * t2) >> 8; /* 0..65536 */
        uint32_t g = ae_isqrt(s2);                 /* 0..256 */
        if (g > 256u) g = 256u;
        g_ae_pan_lut[i] = (int16_t)g;
    }
    g_ae_pan_lut[0] = 0;
    g_ae_pan_lut[256] = 256;
    g_ae_pan_lut_ready = 1;
}

/*
 * Computes constant-power stereo volume with clean distance attenuation.
 * Replaces buggy dw1.exe octant math @ 0x0047E1A2 / 0x0049B6CA.
 *
 *   base_l, base_r: original 0..256 gains
 *   dx, dy:         target_hex - cam_center_hex
 *   out_l, out_r:   0..256 final gains (before optional 80% global scaling)
 */
static void ae_calc_spatial_vol(
    int32_t base_l, int32_t base_r,
    int32_t dx, int32_t dy,
    int32_t *out_l, int32_t *out_r
) {
    ae_init_pan_lut();
    uint32_t d2 = (uint32_t)(dx * dx + dy * dy);
    int32_t dist = (int32_t)ae_isqrt(d2);

    /* Viewport-aware spatial attenuation & panning (scales cleanly from 800x600 up to 4K!) */
    int32_t sx = *(volatile int32_t *)0x004F97ECu;
    int32_t sy = *(volatile int32_t *)0x004F97F0u;
    int32_t half_w = (sx > 0) ? (sx / 112) : 8;
    int32_t half_h = (sy > 0) ? (sy / 92)  : 7;
    if (half_w < 8) half_w = 8;
    if (half_h < 7) half_h = 7;

    int32_t vis_r  = (half_w > half_h) ? half_w : half_h;
    int32_t full_r = vis_r / 2;
    if (full_r < 5) full_r = 5;
    int32_t far_r  = vis_r * 2 + 12;

    /* Full volume (256) in inner half of viewport; gentle fade to 176 (~69%) at screen edge;
     * smooth off-screen falloff out to far_r (floor 24). */
    int32_t atten;
    if (dist <= full_r) {
        atten = 256;
    } else if (dist <= vis_r) {
        atten = 256 - ((dist - full_r) * (256 - 176)) / (vis_r - full_r);
    } else if (dist >= far_r) {
        atten = 24;
    } else {
        atten = 176 - ((dist - vis_r) * (176 - 24)) / (far_r - vis_r);
    }

    /* Pan position: dx in [-pan_max..+pan_max] maps smoothly to pan_idx in [0..256] */
    int32_t pan_max = (half_w > 14) ? half_w : 14;
    int32_t pan_dx = dx;
    if (pan_dx < -pan_max) pan_dx = -pan_max;
    if (pan_dx >  pan_max) pan_dx =  pan_max;
    int32_t pan_idx = ((pan_dx + pan_max) * 256) / (pan_max * 2); /* 0 = full left, 128 = center, 256 = full right */

    /* Center gain is 181 (~0.707); normalize so centered sound keeps full base volume (256) */
    int32_t gain_r = (g_ae_pan_lut[pan_idx] * 256) / 181;
    int32_t gain_l = (g_ae_pan_lut[256 - pan_idx] * 256) / 181;
    /* Cap single-side boost smoothly so hard-panned sounds don't clip unnecessarily */
    if (gain_l > 304) gain_l = 304;
    if (gain_r > 304) gain_r = 304;

    int32_t vl = (((base_l * atten) >> 8) * gain_l) >> 8;
    int32_t vr = (((base_r * atten) >> 8) * gain_r) >> 8;

    if (vl < 0) vl = 0;
    if (vl > 256) vl = 256;
    if (vr < 0) vr = 0;
    if (vr > 256) vr = 256;
    *out_l = vl;
    *out_r = vr;
}

/*
 * Smooth soft-clipper for 24-bit fixed-point mix accumulator (where +/-0x7FFFFF = +/-32767.99).
 * Input: acc in 24-bit scale (sample * vol, with vol 256 = 1.0x).
 * Linear below 75% full scale (24576), gently compresses peaks between 24576..65536
 * down into 24576..32767 so heavy battles stay punchy without harsh digital clipping.
 */
static int16_t ae_soft_clip(int32_t acc24) {
    int32_t s = acc24 >> 8; /* convert 24-bit accum to nominal int16 range */
    int32_t neg = (s < 0);
    int32_t a = neg ? -s : s;
    const int32_t knee = 24576; /* 0.75 * 32768 */
    const int32_t head = 8191;  /* 32767 - knee */
    int32_t out;
    if (a <= knee) {
        out = a;
    } else {
        int32_t excess = a - knee;
        /* Rational saturation: out = knee + head * excess / (excess + head) */
        if (excess > 1000000) {
            out = 32767;
        } else {
            out = knee + (int32_t)(((int64_t)head * excess) / (excess + head));
            if (out > 32767) out = 32767;
        }
    }
    return neg ? (int16_t)(-out) : (int16_t)out;
}

/* ============================================================================
 * Open-Addressing Pointer -> Sound-ID Hash Table
 * ============================================================================ */

static uint32_t ae_hash_ptr(const void *p) {
    uint32_t x = (uint32_t)(uintptr_t)p;
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x & (AE_HASH_CAP - 1u);
}

static void ae_hash_put(ae_ptr_entry_t *tbl, const void *ptr, int32_t sound_id) {
    if (!ptr) return;
    uint32_t idx = ae_hash_ptr(ptr);
    for (uint32_t i = 0; i < AE_HASH_CAP; ++i) {
        uint32_t slot = (idx + i) & (AE_HASH_CAP - 1u);
        if (!tbl[slot].used || tbl[slot].ptr == ptr) {
            tbl[slot].ptr = ptr;
            tbl[slot].sound_id = sound_id;
            tbl[slot].used = 1;
            return;
        }
    }
}

static int32_t ae_hash_get(const ae_ptr_entry_t *tbl, const void *ptr) {
    if (!ptr) return -1;
    uint32_t idx = ae_hash_ptr(ptr);
    for (uint32_t i = 0; i < AE_HASH_CAP; ++i) {
        uint32_t slot = (idx + i) & (AE_HASH_CAP - 1u);
        if (!tbl[slot].used) return -1;
        if (tbl[slot].ptr == ptr) return tbl[slot].sound_id;
    }
    return -1;
}

/* ============================================================================
 * Portable RIFF/WAVE Parser (PCM 8-bit unsigned / 16-bit signed, Mono/Stereo)
 * Cleanly skips LIST, INFO, JUNK, fact, cue, smpl, id3, and unknown chunks.
 * ============================================================================ */

static uint16_t ae_rd16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t ae_rd32(const uint8_t *p) {
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

/* Allocator callbacks allow host tests to use malloc/free and Win32 to use HeapAlloc/HeapFree */
typedef void *(*ae_alloc_fn)(size_t bytes);
typedef void  (*ae_free_fn)(void *ptr);

static int ae_parse_wav_memory(
    const uint8_t *buf, uint32_t buf_len,
    int32_t sound_id,
    ae_alloc_fn alloc_fn,
    ae_wav_data_t *out
) {
    if (!buf || buf_len < 44 || !out || !alloc_fn) return 0;
    if (memcmp(buf, "RIFF", 4) != 0 || memcmp(buf + 8, "WAVE", 4) != 0) return 0;

    uint32_t riff_size = ae_rd32(buf + 4);
    uint32_t limit = buf_len;
    if (riff_size + 8u < limit && riff_size >= 4u) {
        limit = riff_size + 8u;
    }

    int      have_fmt = 0;
    uint16_t fmt_tag = 0;
    uint16_t channels = 0;
    uint32_t sample_rate = 0;
    uint16_t bits = 0;
    const uint8_t *data_ptr = NULL;
    uint32_t data_size = 0;

    uint32_t pos = 12;
    while (pos + 8u <= limit) {
        const uint8_t *ch_id = buf + pos;
        uint32_t ch_sz = ae_rd32(buf + pos + 4);
        pos += 8u;
        if (ch_sz > limit - pos) break;

        if (memcmp(ch_id, "fmt ", 4) == 0 && ch_sz >= 16u) {
            fmt_tag     = ae_rd16(buf + pos);
            channels    = ae_rd16(buf + pos + 2);
            sample_rate = ae_rd32(buf + pos + 4);
            bits        = ae_rd16(buf + pos + 14);
            have_fmt    = 1;
        } else if (memcmp(ch_id, "data", 4) == 0) {
            data_ptr  = buf + pos;
            data_size = ch_sz;
            if (have_fmt) break;
        }
        /* Word-align chunk advance (RIFF spec: odd-sized chunks have 1 pad byte) */
        pos += ch_sz + (ch_sz & 1u);
    }

    if (!have_fmt || !data_ptr || data_size == 0) return 0;
    if (fmt_tag != 1) return 0; /* Only uncompressed PCM */
    if (channels != 1 && channels != 2) return 0;
    if (bits != 8 && bits != 16) return 0;
    if (sample_rate < 4000 || sample_rate > 192000) return 0;

    uint32_t bytes_per_sample = (uint32_t)(bits / 8);
    uint32_t frame_bytes = (uint32_t)channels * bytes_per_sample;
    uint32_t num_frames = data_size / frame_bytes;
    if (num_frames == 0) return 0;

    uint32_t total_samples = num_frames * (uint32_t)channels;
    if (total_samples > AE_MAX_WAV_BYTES / sizeof(int16_t)) return 0;

    int16_t *pcm = (int16_t *)alloc_fn((size_t)total_samples * sizeof(int16_t));
    if (!pcm) return 0;

    if (bits == 16) {
        for (uint32_t i = 0; i < total_samples; ++i) {
            pcm[i] = (int16_t)ae_rd16(data_ptr + i * 2u);
        }
    } else {
        /* 8-bit PCM WAV is unsigned [0..255], centered at 128 */
        for (uint32_t i = 0; i < total_samples; ++i) {
            pcm[i] = (int16_t)(((int32_t)data_ptr[i] - 128) << 8);
        }
    }

    out->sound_id    = sound_id;
    out->sample_rate = (int32_t)sample_rate;
    out->channels    = (int32_t)channels;
    out->num_frames  = num_frames;
    out->pcm         = pcm;
    return 1;
}

/* ============================================================================
 * Ikarion 4-bit IMA-ADPCM Single-Sample Decoder (exact match to 0x004C0266)
 * ============================================================================ */

static int32_t ae_adpcm_next_sample(ae_voice_t *v, const ae_adpcm_tables_t *tbl) {
    uint32_t nib;
    if (v->adpcm_has_low) {
        nib = v->adpcm_nibble_low;
        v->adpcm_has_low = 0;
        if (v->adpcm_rem > 0) {
            v->adpcm_cur++;
            v->adpcm_rem--;
        }
        if (v->adpcm_rem == 0) {
            if (v->loop_flag == 1 && v->adpcm_start && v->adpcm_len > 0) {
                v->adpcm_cur = v->adpcm_start;
                v->adpcm_rem = v->adpcm_len;
                v->adpcm_step = 0;
                v->adpcm_pred = 0;
            } else if (v->loop_flag == 2 && v->next_ptr && v->next_len > 0) {
                v->adpcm_cur = v->next_ptr;
                v->adpcm_start = v->next_ptr;
                v->adpcm_rem = v->next_len;
                v->adpcm_len = v->next_len;
                v->adpcm_step = 0;
                v->adpcm_pred = 0;
                v->loop_flag = 0;
            } else {
                v->active = 0;
            }
        }
    } else {
        if (v->adpcm_rem == 0 || !v->adpcm_cur) {
            v->active = 0;
            return v->adpcm_pred;
        }
        uint8_t byte = v->adpcm_cur[0];
        nib = (uint32_t)(byte >> 4);               /* HIGH nibble first */
        v->adpcm_nibble_low = (uint8_t)(byte & 0x0Fu);
        v->adpcm_has_low = 1;
    }

    int32_t step_idx = v->adpcm_step;
    if (step_idx < 0) step_idx = 0;
    if (step_idx > 88) step_idx = 88;

    int32_t delta = tbl->step_mul_table[((nib & 7u) << 7) + (uint32_t)step_idx];
    if (nib & 8u) {
        v->adpcm_pred -= delta;
    } else {
        v->adpcm_pred += delta;
    }

    step_idx += tbl->index_table[nib];
    if (step_idx < 0) step_idx = 0;
    if (step_idx > 88) step_idx = 88;
    v->adpcm_step = step_idx;

    return v->adpcm_pred;
}

/*
 * Mixes all active voices into interleaved 16-bit stereo PCM output buffer.
 * Uses 32-bit stereo accumulator + soft-clipper + linear resampling to out_rate.
 */
static void ae_mix_render_stereo(
    ae_voice_t *voices,
    int32_t *accum,               /* must hold out_frames * 2 int32_t entries */
    int16_t *out_pcm,             /* must hold out_frames * 2 int16_t entries */
    uint32_t out_frames,
    int32_t out_rate,
    const ae_adpcm_tables_t *tbl
) {
    memset(accum, 0, (size_t)out_frames * 2u * sizeof(int32_t));

    for (int i = 0; i < AE_MAX_VOICES; ++i) {
        ae_voice_t *v = &voices[i];
        if (!v->active) continue;

        int32_t vl = v->vol_left;
        int32_t vr = v->vol_right;

        if (v->is_wav && v->wav && v->wav->pcm && v->wav->num_frames > 0) {
            const ae_wav_data_t *w = v->wav;
            uint32_t step_fp = (uint32_t)(((uint64_t)(uint32_t)w->sample_rate << 16) / (uint32_t)out_rate);
            if (step_fp == 0) step_fp = 1;

            for (uint32_t f = 0; f < out_frames; ++f) {
                uint32_t p0 = v->wav_pos;
                if (p0 >= w->num_frames) {
                    if (v->loop_flag == 1) {
                        p0 = 0;
                        v->wav_pos = 0;
                        v->wav_phase_fp = 0;
                    } else {
                        v->active = 0;
                        break;
                    }
                }
                uint32_t p1 = p0 + 1u;
                if (p1 >= w->num_frames) {
                    p1 = (v->loop_flag == 1) ? 0u : p0;
                }
                int32_t frac = (int32_t)(v->wav_phase_fp & 0xFFFFu);
                int32_t sl, sr;
                if (w->channels == 1) {
                    int32_t s0 = w->pcm[p0];
                    int32_t s1 = w->pcm[p1];
                    int32_t s = s0 + (((s1 - s0) * frac) >> 16);
                    sl = s;
                    sr = s;
                } else {
                    int32_t l0 = w->pcm[p0 * 2u];
                    int32_t r0 = w->pcm[p0 * 2u + 1u];
                    int32_t l1 = w->pcm[p1 * 2u];
                    int32_t r1 = w->pcm[p1 * 2u + 1u];
                    sl = l0 + (((l1 - l0) * frac) >> 16);
                    sr = r0 + (((r1 - r0) * frac) >> 16);
                }

                accum[f * 2u]      += sl * vl;
                accum[f * 2u + 1u] += sr * vr;

                v->wav_phase_fp += step_fp;
                v->wav_pos += (v->wav_phase_fp >> 16);
                v->wav_phase_fp &= 0xFFFFu;
                if (v->wav_pos >= w->num_frames) {
                    if (v->loop_flag == 1) {
                        v->wav_pos %= w->num_frames;
                    } else {
                        v->active = 0;
                        break;
                    }
                }
            }
        } else if (!v->is_wav) {
            int32_t src_rate = v->adpcm_src_rate;
            if (src_rate <= 0) src_rate = out_rate;
            uint32_t step_fp = (uint32_t)(((uint64_t)(uint32_t)src_rate << 16) / (uint32_t)out_rate);
            if (step_fp == 0) step_fp = 1;

            /* Fast path: exact 1:1 rate (no interpolation overhead) */
            if (step_fp == 65536u) {
                for (uint32_t f = 0; f < out_frames; ++f) {
                    if (!v->active) break;
                    int32_t s = ae_adpcm_next_sample(v, tbl);
                    accum[f * 2u]      += s * vl;
                    accum[f * 2u + 1u] += s * vr;
                }
            } else {
                for (uint32_t f = 0; f < out_frames; ++f) {
                    int32_t frac = (int32_t)(v->adpcm_phase_fp & 0xFFFFu);
                    int32_t s0 = v->adpcm_prev_s;
                    int32_t s1 = v->adpcm_curr_s;
                    int32_t s = s0 + (((s1 - s0) * frac) >> 16);
                    accum[f * 2u]      += s * vl;
                    accum[f * 2u + 1u] += s * vr;

                    v->adpcm_phase_fp += step_fp;
                    uint32_t adv = v->adpcm_phase_fp >> 16;
                    v->adpcm_phase_fp &= 0xFFFFu;
                    while (adv > 0 && v->active) {
                        v->adpcm_prev_s = v->adpcm_curr_s;
                        v->adpcm_curr_s = ae_adpcm_next_sample(v, tbl);
                        adv--;
                    }
                    if (!v->active) break;
                }
            }
        }
    }

    for (uint32_t f = 0; f < out_frames * 2u; ++f) {
        out_pcm[f] = ae_soft_clip(accum[f]);
    }
}

/* ============================================================================
 * Win32 Runtime Integration (Hooks, Dynamic winmm.dll, WAV Loader, WaveOut)
 * ============================================================================ */

#ifdef _WIN32

/* Minimal WinMM waveOut definitions (avoids linking -lwinmm or <mmsystem.h>) */
typedef HANDLE AE_HWAVEOUT;
typedef UINT   AE_MMRESULT;

#define AE_WAVE_MAPPER       ((UINT)-1)
#define AE_WAVE_FORMAT_PCM   1
#define AE_CALLBACK_EVENT    0x00050000u
#define AE_WHDR_DONE         0x00000001u
#define AE_WHDR_PREPARED     0x00000002u

typedef struct {
    WORD  wFormatTag;
    WORD  nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD  nBlockAlign;
    WORD  wBitsPerSample;
    WORD  cbSize;
} AE_WAVEFORMATEX;

typedef struct ae_wavehdr {
    LPSTR              lpData;
    DWORD              dwBufferLength;
    DWORD              dwBytesRecorded;
    DWORD              dwUser;
    DWORD              dwFlags;
    DWORD              dwLoops;
    struct ae_wavehdr *lpNext;
    DWORD              reserved;
} AE_WAVEHDR;

typedef AE_MMRESULT (WINAPI *fn_waveOutOpen)(AE_HWAVEOUT*, UINT, const AE_WAVEFORMATEX*, DWORD, DWORD, DWORD);
typedef AE_MMRESULT (WINAPI *fn_waveOutPrepareHeader)(AE_HWAVEOUT, AE_WAVEHDR*, UINT);
typedef AE_MMRESULT (WINAPI *fn_waveOutUnprepareHeader)(AE_HWAVEOUT, AE_WAVEHDR*, UINT);
typedef AE_MMRESULT (WINAPI *fn_waveOutWrite)(AE_HWAVEOUT, AE_WAVEHDR*, UINT);
typedef AE_MMRESULT (WINAPI *fn_waveOutReset)(AE_HWAVEOUT);
typedef AE_MMRESULT (WINAPI *fn_waveOutClose)(AE_HWAVEOUT);

static HMODULE                  g_ae_winmm = NULL;
static fn_waveOutOpen           g_pWaveOutOpen = NULL;
static fn_waveOutPrepareHeader  g_pWaveOutPrepareHeader = NULL;
static fn_waveOutUnprepareHeader g_pWaveOutUnprepareHeader = NULL;
static fn_waveOutWrite          g_pWaveOutWrite = NULL;
static fn_waveOutReset          g_pWaveOutReset = NULL;
static fn_waveOutClose          g_pWaveOutClose = NULL;

/* Config read from dw1_cheats.ini [Audio] */
static int g_ae_cfg_upgrade    = 1;
static int g_ae_cfg_wav        = 1;
static int g_ae_cfg_ext_ch     = 1;
static int g_ae_cfg_stereo     = 1;
static int g_ae_cfg_44k        = 1;
static int g_ae_cfg_slot6_fix  = 1;
static int g_ae_cfg_log        = 0;

static char g_ae_sounds_dir[MAX_PATH] = ".\\sounds";
static char g_ae_log_path[MAX_PATH]   = ".\\dw1_audio.log";
static int  g_ae_log_plays            = 0;
static int  g_ae_log_renders          = 0;

static void ae_log_str(const char *msg) {
    if (!g_ae_cfg_log || !msg) return;
    HANDLE hf = CreateFileA(g_ae_log_path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL,
                            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) return;
    DWORD bw = 0;
    WriteFile(hf, msg, (DWORD)lstrlenA(msg), &bw, NULL);
    WriteFile(hf, "\r\n", 2, &bw, NULL);
    CloseHandle(hf);
}

/* Engine runtime state */
static CRITICAL_SECTION g_ae_cs;
static int              g_ae_cs_ready = 0;
static AE_HWAVEOUT      g_ae_hWaveOut = NULL;
static HANDLE           g_ae_event = NULL;
static HANDLE           g_ae_thread = NULL;
static AE_WAVEHDR       g_ae_hdrs[AE_NUM_WAVE_BUFS];
static int32_t          g_ae_accum[AE_MAX_FRAMES_BUF * 2];
static int32_t          g_ae_out_rate = 44100;
static int32_t          g_ae_orig_rate = 22050;
static uint32_t         g_ae_frames_per_buf = AE_DEFAULT_FRAMES;
static volatile LONG    g_ae_running = 0;
static uint32_t         g_ae_tick = 1;

static ae_voice_t        g_ae_voices[AE_MAX_VOICES];
static ae_spatial_slot_t g_ae_spatial[AE_SPATIAL_SLOTS];
static ae_ptr_entry_t    g_ae_ptr_map[AE_HASH_CAP];

static ae_wav_data_t g_ae_wav_cache[AE_WAV_CACHE_CAP];
static int32_t       g_ae_wav_count = 0;
static int32_t       g_ae_neg_cache[AE_NEG_CACHE_CAP];
static uint8_t       g_ae_neg_used[AE_NEG_CACHE_CAP];

static const ae_adpcm_tables_t g_ae_dw1_tbl = {
    (const int32_t *)0x004FCF94u,
    (const int32_t *)0x004FCFD4u
};

/* Original dw1.exe trampoline function pointers */
typedef void *(__cdecl *fn_dw1_load_sound_by_id)(int32_t sound_id, uint32_t *out_size);
typedef void  (__cdecl *fn_dw1_load_ambient_slot)(int32_t slot, int32_t sound_id);
static fn_dw1_load_sound_by_id  g_orig_load_sound_by_id  = NULL;
static fn_dw1_load_ambient_slot g_orig_load_ambient_slot = NULL;
static uint8_t g_tramp_load_snd[16];
static uint8_t g_tramp_load_amb[16];

static void *ae_heap_alloc(size_t n) {
    return HeapAlloc(GetProcessHeap(), 0, n);
}
static void ae_heap_free(void *p) {
    if (p) HeapFree(GetProcessHeap(), 0, p);
}

static int ae_load_winmm(void) {
    if (g_pWaveOutOpen) return 1;
    g_ae_winmm = GetModuleHandleA("winmm.dll");
    if (!g_ae_winmm) g_ae_winmm = LoadLibraryA("winmm.dll");
    if (!g_ae_winmm) return 0;

    g_pWaveOutOpen           = (fn_waveOutOpen)GetProcAddress(g_ae_winmm, "waveOutOpen");
    g_pWaveOutPrepareHeader  = (fn_waveOutPrepareHeader)GetProcAddress(g_ae_winmm, "waveOutPrepareHeader");
    g_pWaveOutUnprepareHeader = (fn_waveOutUnprepareHeader)GetProcAddress(g_ae_winmm, "waveOutUnprepareHeader");
    g_pWaveOutWrite          = (fn_waveOutWrite)GetProcAddress(g_ae_winmm, "waveOutWrite");
    g_pWaveOutReset          = (fn_waveOutReset)GetProcAddress(g_ae_winmm, "waveOutReset");
    g_pWaveOutClose          = (fn_waveOutClose)GetProcAddress(g_ae_winmm, "waveOutClose");

    return (g_pWaveOutOpen && g_pWaveOutPrepareHeader && g_pWaveOutWrite &&
            g_pWaveOutReset && g_pWaveOutClose) ? 1 : 0;
}

static int ae_neg_has(int32_t sound_id) {
    uint32_t idx = ((uint32_t)sound_id * 2654435761u) & (AE_NEG_CACHE_CAP - 1u);
    for (uint32_t i = 0; i < AE_NEG_CACHE_CAP; ++i) {
        uint32_t s = (idx + i) & (AE_NEG_CACHE_CAP - 1u);
        if (!g_ae_neg_used[s]) return 0;
        if (g_ae_neg_cache[s] == sound_id) return 1;
    }
    return 0;
}

static void ae_neg_add(int32_t sound_id) {
    uint32_t idx = ((uint32_t)sound_id * 2654435761u) & (AE_NEG_CACHE_CAP - 1u);
    for (uint32_t i = 0; i < AE_NEG_CACHE_CAP; ++i) {
        uint32_t s = (idx + i) & (AE_NEG_CACHE_CAP - 1u);
        if (!g_ae_neg_used[s] || g_ae_neg_cache[s] == sound_id) {
            g_ae_neg_used[s] = 1;
            g_ae_neg_cache[s] = sound_id;
            return;
        }
    }
}

/* Format decimal int without sprintf/CRT bloat */
static void ae_build_wav_path(char *dst, int32_t sound_id) {
    char *p = dst;
    const char *dir = g_ae_sounds_dir;
    while (*dir && (p - dst) < MAX_PATH - 20) *p++ = *dir++;
    *p++ = '\\';
    char num[16];
    int n = 0;
    uint32_t v = (sound_id < 0) ? 0u : (uint32_t)sound_id;
    do {
        num[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    } while (v && n < 15);
    while (n > 0) *p++ = num[--n];
    *p++ = '.'; *p++ = 'w'; *p++ = 'a'; *p++ = 'v'; *p = '\0';
}

/* Looks up cached WAV override or loads <game_dir>\sounds\<ID>.wav (with negative cache). */
static const ae_wav_data_t *ae_get_wav_override(int32_t sound_id) {
    if (!g_ae_cfg_wav || sound_id < 0) return NULL;

    for (int32_t i = 0; i < g_ae_wav_count; ++i) {
        if (g_ae_wav_cache[i].sound_id == sound_id) {
            return &g_ae_wav_cache[i];
        }
    }
    if (ae_neg_has(sound_id)) return NULL;
    if (g_ae_wav_count >= AE_WAV_CACHE_CAP) return NULL;

    char path[MAX_PATH];
    ae_build_wav_path(path, sound_id);

    HANDLE hf = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hf == INVALID_HANDLE_VALUE) {
        ae_neg_add(sound_id);
        return NULL;
    }

    DWORD fsize = GetFileSize(hf, NULL);
    if (fsize < 44u || fsize > AE_MAX_WAV_BYTES || fsize == INVALID_FILE_SIZE) {
        CloseHandle(hf);
        ae_neg_add(sound_id);
        return NULL;
    }

    uint8_t *raw = (uint8_t *)ae_heap_alloc(fsize);
    if (!raw) {
        CloseHandle(hf);
        return NULL;
    }

    DWORD read_bytes = 0;
    BOOL ok = ReadFile(hf, raw, fsize, &read_bytes, NULL);
    CloseHandle(hf);
    if (!ok || read_bytes != fsize) {
        ae_heap_free(raw);
        ae_neg_add(sound_id);
        return NULL;
    }

    ae_wav_data_t parsed;
    memset(&parsed, 0, sizeof(parsed));
    int parsed_ok = ae_parse_wav_memory(raw, fsize, sound_id, ae_heap_alloc, &parsed);
    ae_heap_free(raw);

    if (!parsed_ok) {
        ae_neg_add(sound_id);
        return NULL;
    }

    g_ae_wav_cache[g_ae_wav_count] = parsed;
    return &g_ae_wav_cache[g_ae_wav_count++];
}

/* Camera center hex coordinates matching dw1.exe @ 0x0047E12C & 0x0049B5C2 */
static void ae_get_cam_center(int32_t *cx, int32_t *cy) {
    int32_t vx = (int32_t)(*(volatile int16_t *)0x004F97E0u);
    int32_t vy = (int32_t)(*(volatile int16_t *)0x004F97E4u);
    int32_t sx = *(volatile int32_t *)0x004F97ECu;
    int32_t sy = *(volatile int32_t *)0x004F97F0u;
    *cx = (vx / 56) - 8 + (sx / 112);
    *cy = (vy / 46) - 8 + (sy / 92);
}

static void ae_free_wave_buffers(void) {
    for (int i = 0; i < AE_NUM_WAVE_BUFS; ++i) {
        if (g_ae_hdrs[i].lpData) {
            if (g_ae_hWaveOut && g_pWaveOutUnprepareHeader && (g_ae_hdrs[i].dwFlags & AE_WHDR_PREPARED)) {
                g_pWaveOutUnprepareHeader(g_ae_hWaveOut, &g_ae_hdrs[i], sizeof(AE_WAVEHDR));
            }
            ae_heap_free(g_ae_hdrs[i].lpData);
            g_ae_hdrs[i].lpData = NULL;
        }
        memset(&g_ae_hdrs[i], 0, sizeof(AE_WAVEHDR));
    }
}

static void ae_stop_audio_thread(void) {
    InterlockedExchange(&g_ae_running, 0);
    *(volatile uint32_t *)0x006058F0u = 0;
    if (g_ae_event) SetEvent(g_ae_event);
    if (g_ae_thread) {
        WaitForSingleObject(g_ae_thread, 2000);
        CloseHandle(g_ae_thread);
        g_ae_thread = NULL;
    }
}

/* Dedicated high-priority audio pump thread driven by CALLBACK_EVENT (100% Win10/11 deadlock-free) */
static DWORD WINAPI ae_audio_thread_proc(LPVOID param) {
    (void)param;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    while (InterlockedCompareExchange(&g_ae_running, 0, 0) != 0) {
        WaitForSingleObject(g_ae_event, 20);
        if (InterlockedCompareExchange(&g_ae_running, 0, 0) == 0) break;
        if (!g_ae_hWaveOut) break;

        for (int i = 0; i < AE_NUM_WAVE_BUFS; ++i) {
            if (InterlockedCompareExchange(&g_ae_running, 0, 0) == 0) break;
            AE_WAVEHDR *hdr = &g_ae_hdrs[i];
            if (!hdr->lpData) continue;
            if (!(hdr->dwFlags & AE_WHDR_DONE)) continue;

            EnterCriticalSection(&g_ae_cs);
            ae_mix_render_stereo(
                g_ae_voices, g_ae_accum, (int16_t *)hdr->lpData,
                g_ae_frames_per_buf, g_ae_out_rate, &g_ae_dw1_tbl
            );
            LeaveCriticalSection(&g_ae_cs);

            if (g_ae_cfg_log && g_ae_log_renders < 8) {
                int32_t peak = 0;
                const int16_t *pcm = (const int16_t *)hdr->lpData;
                for (uint32_t k = 0; k < g_ae_frames_per_buf * 2u; ++k) {
                    int32_t a = pcm[k] < 0 ? -pcm[k] : pcm[k];
                    if (a > peak) peak = a;
                }
                if (peak > 0 || g_ae_log_renders < 2) {
                    char lb[96];
                    wsprintfA(lb, "render buf=%d peak=%ld", i, (long)peak);
                    ae_log_str(lb);
                    g_ae_log_renders++;
                }
            }

            hdr->dwFlags &= ~AE_WHDR_DONE;
            AE_MMRESULT r = g_pWaveOutWrite(g_ae_hWaveOut, hdr, sizeof(AE_WAVEHDR));
            if (r != 0) {
                *(volatile uint32_t *)0x006056C4u = r;
                InterlockedExchange(&g_ae_running, 0);
                *(volatile uint32_t *)0x006058F0u = 0;
                break;
            }
        }
    }
    return 0;
}

/* ============================================================================
 * Hooked dw1.exe Audio API Functions (all __cdecl)
 * ============================================================================ */

static int __cdecl ae_hook_audio_init(int sample_rate, int frames_per_buf) {
    if (*(volatile uint32_t *)0x004FCDE8u != 0) return -1;
    if (sample_rate != 44100 && sample_rate != 22050 && sample_rate != 11025 && sample_rate != 8000) {
        return -1;
    }
    if (!ae_load_winmm()) return -1;

    EnterCriticalSection(&g_ae_cs);

    g_ae_orig_rate = sample_rate;
    if (g_ae_cfg_44k) {
        g_ae_out_rate = 44100;
        g_ae_frames_per_buf = 512u; /* 4 x 512 = 46.4 ms total latency (original was 371.5 ms!) */
    } else {
        g_ae_out_rate = sample_rate;
        uint32_t f = (sample_rate >= 22050) ? 256u : (uint32_t)(frames_per_buf & ~1);
        if (f == 0) f = AE_DEFAULT_FRAMES;
        if (f > AE_MAX_FRAMES_BUF) f = AE_MAX_FRAMES_BUF;
        g_ae_frames_per_buf = f;
    }

    memset(g_ae_voices, 0, sizeof(g_ae_voices));
    memset(g_ae_spatial, 0, sizeof(g_ae_spatial));
    *(volatile uint32_t *)0x006058E0u = (uint32_t)g_ae_out_rate;
    *(volatile uint32_t *)0x006058F0u = 0;
    *(volatile uint32_t *)0x006058F4u = 0;
    *(volatile uint32_t *)0x00502358u = 0;

    g_ae_hWaveOut = NULL;
    ae_free_wave_buffers();

    if (!g_ae_event) {
        g_ae_event = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (!g_ae_event) {
            LeaveCriticalSection(&g_ae_cs);
            return -1;
        }
    } else {
        ResetEvent(g_ae_event);
    }

    uint32_t buf_bytes = g_ae_frames_per_buf * 4u;
    for (int i = 0; i < AE_NUM_WAVE_BUFS; ++i) {
        g_ae_hdrs[i].lpData = (LPSTR)ae_heap_alloc(buf_bytes);
        g_ae_hdrs[i].dwBufferLength = buf_bytes;
        if (!g_ae_hdrs[i].lpData) {
            ae_free_wave_buffers();
            LeaveCriticalSection(&g_ae_cs);
            return -1;
        }
        memset(g_ae_hdrs[i].lpData, 0, buf_bytes);
    }

    AE_WAVEFORMATEX wfx;
    memset(&wfx, 0, sizeof(wfx));
    wfx.wFormatTag      = AE_WAVE_FORMAT_PCM;
    wfx.nChannels       = 2;
    wfx.nSamplesPerSec  = (DWORD)g_ae_out_rate;
    wfx.nBlockAlign     = 4;
    wfx.nAvgBytesPerSec = (DWORD)(g_ae_out_rate * 4);
    wfx.wBitsPerSample  = 16;

    AE_MMRESULT res = g_pWaveOutOpen(
        &g_ae_hWaveOut, AE_WAVE_MAPPER, &wfx,
        (DWORD)(uintptr_t)g_ae_event,
        0,
        AE_CALLBACK_EVENT
    );
    *(volatile uint32_t *)0x006058F4u = (uint32_t)(uintptr_t)g_ae_hWaveOut;
    *(volatile uint32_t *)0x006056C4u = res;

    if (g_ae_cfg_log) {
        char lb[128];
        wsprintfA(lb, "audio_init(rate=%d, frames=%d) -> out=%ld buf=%lu waveOutOpen=%lu hwo=%p",
                  sample_rate, frames_per_buf, (long)g_ae_out_rate,
                  (unsigned long)g_ae_frames_per_buf, (unsigned long)res, (void *)g_ae_hWaveOut);
        ae_log_str(lb);
    }

    if (res == 0) {
        *(volatile uint32_t *)0x004FCDE8u = 1;
    } else {
        ae_free_wave_buffers();
        g_ae_hWaveOut = NULL;
    }

    LeaveCriticalSection(&g_ae_cs);
    return (int)res;
}

static int __cdecl ae_hook_audio_start(void) {
    if (*(volatile uint32_t *)0x004FCDE8u != 1) return 0;
    if (InterlockedCompareExchange(&g_ae_running, 0, 0) != 0) return 1;
    if (!g_ae_hWaveOut || !g_ae_event) return 0;

    ResetEvent(g_ae_event);
    InterlockedExchange(&g_ae_running, 1);
    *(volatile uint32_t *)0x006058F0u = 1;

    AE_MMRESULT res = 0;
    for (int i = 0; i < AE_NUM_WAVE_BUFS; ++i) {
        EnterCriticalSection(&g_ae_cs);
        ae_mix_render_stereo(
            g_ae_voices, g_ae_accum, (int16_t *)g_ae_hdrs[i].lpData,
            g_ae_frames_per_buf, g_ae_out_rate, &g_ae_dw1_tbl
        );
        LeaveCriticalSection(&g_ae_cs);
        if (!(g_ae_hdrs[i].dwFlags & AE_WHDR_PREPARED)) {
            res = g_pWaveOutPrepareHeader(g_ae_hWaveOut, &g_ae_hdrs[i], sizeof(AE_WAVEHDR));
            if (res != 0) break;
        }
        g_ae_hdrs[i].dwFlags &= ~AE_WHDR_DONE;
        res = g_pWaveOutWrite(g_ae_hWaveOut, &g_ae_hdrs[i], sizeof(AE_WAVEHDR));
        if (res != 0) break;
    }

    if (res == 0) {
        g_ae_thread = CreateThread(NULL, 0, ae_audio_thread_proc, NULL, 0, NULL);
        if (!g_ae_thread) {
            InterlockedExchange(&g_ae_running, 0);
            *(volatile uint32_t *)0x006058F0u = 0;
            res = 1;
        }
    } else {
        InterlockedExchange(&g_ae_running, 0);
        *(volatile uint32_t *)0x006058F0u = 0;
    }

    *(volatile uint32_t *)0x006056C4u = res;
    *(volatile uint32_t *)0x004FCDE8u = 2;
    if (g_ae_cfg_log) {
        char lb[96];
        wsprintfA(lb, "audio_start() -> res=%lu thread=%p running=%ld",
                  (unsigned long)res, (void *)g_ae_thread, (long)g_ae_running);
        ae_log_str(lb);
    }
    return (int)res;
}

static int __cdecl ae_hook_audio_close(void) {
    if (*(volatile uint32_t *)0x004FCDE8u == 0 && !g_ae_hWaveOut) return 0;
    ae_stop_audio_thread();
    if (g_ae_hWaveOut) {
        if (g_pWaveOutReset) g_pWaveOutReset(g_ae_hWaveOut);
        ae_free_wave_buffers();
        if (g_pWaveOutClose) g_pWaveOutClose(g_ae_hWaveOut);
        g_ae_hWaveOut = NULL;
    }
    if (g_ae_event) {
        CloseHandle(g_ae_event);
        g_ae_event = NULL;
    }
    *(volatile uint32_t *)0x006058F4u = 0;
    *(volatile uint32_t *)0x004FCDE8u = 0;
    return 1;
}

static int __cdecl ae_hook_channel_stop(int ch) {
    if (ch < 0) {
        if (*(volatile uint32_t *)0x004FCDE8u != 2) return 0;
        ae_stop_audio_thread();
        if (g_ae_hWaveOut && g_pWaveOutReset) {
            g_pWaveOutReset(g_ae_hWaveOut);
        }
        *(volatile uint32_t *)0x004FCDE8u = 1;
        return 1;
    }
    if (ch >= AE_LOGIC_CHANNELS) return 1;

    EnterCriticalSection(&g_ae_cs);
    g_ae_voices[ch].active = 0;
    g_ae_voices[ch].adpcm_rem = 0;
    g_ae_voices[ch].loop_flag = 0;
    /* Also stop any extended-pool voices associated with this logical channel */
    for (int i = AE_POOL_START; i < AE_MAX_VOICES; ++i) {
        if (g_ae_voices[i].active && g_ae_voices[i].logical_ch == ch) {
            g_ae_voices[i].active = 0;
            g_ae_voices[i].adpcm_rem = 0;
            g_ae_voices[i].loop_flag = 0;
        }
    }
    if (ch < AE_SPATIAL_SLOTS) {
        g_ae_spatial[ch].active = 0;
    }
    LeaveCriticalSection(&g_ae_cs);
    return 1;
}

static uint32_t __cdecl ae_hook_channel_get_remaining(int ch) {
    if (ch < 0 || ch >= AE_LOGIC_CHANNELS) return 0;
    EnterCriticalSection(&g_ae_cs);
    uint32_t rem = 0;
    if (g_ae_voices[ch].active) {
        if (g_ae_voices[ch].is_wav && g_ae_voices[ch].wav) {
            rem = (g_ae_voices[ch].wav->num_frames > g_ae_voices[ch].wav_pos)
                ? (g_ae_voices[ch].wav->num_frames - g_ae_voices[ch].wav_pos) * 2u : 0u;
        } else {
            rem = g_ae_voices[ch].adpcm_rem;
        }
    }
    for (int i = AE_POOL_START; i < AE_MAX_VOICES; ++i) {
        if (g_ae_voices[i].active && g_ae_voices[i].logical_ch == ch) {
            uint32_t vr = 0;
            if (g_ae_voices[i].is_wav && g_ae_voices[i].wav) {
                vr = (g_ae_voices[i].wav->num_frames > g_ae_voices[i].wav_pos)
                   ? (g_ae_voices[i].wav->num_frames - g_ae_voices[i].wav_pos) * 2u : 0u;
            } else {
                vr = g_ae_voices[i].adpcm_rem;
            }
            if (vr > rem) rem = vr;
        }
    }
    LeaveCriticalSection(&g_ae_cs);
    return rem;
}

static int __cdecl ae_hook_channel_get_loop_flag(int ch) {
    if (ch < 0 || ch >= AE_LOGIC_CHANNELS) return 0;
    return (int)g_ae_voices[ch].loop_flag;
}

static int __cdecl ae_hook_channel_set_volume(int ch, int vol_l, int vol_r) {
    if (ch < 0 || ch >= AE_LOGIC_CHANNELS) return 1;
    EnterCriticalSection(&g_ae_cs);
    g_ae_voices[ch].vol_left  = vol_l;
    g_ae_voices[ch].vol_right = vol_r;
    for (int i = AE_POOL_START; i < AE_MAX_VOICES; ++i) {
        if (g_ae_voices[i].active && g_ae_voices[i].logical_ch == ch) {
            g_ae_voices[i].vol_left  = vol_l;
            g_ae_voices[i].vol_right = vol_r;
        }
    }
    LeaveCriticalSection(&g_ae_cs);
    return 1;
}

static int ae_pick_pool_voice(void) {
    /* First prefer any free voice in pool 16..63 */
    for (int i = AE_POOL_START; i < AE_MAX_VOICES; ++i) {
        if (!g_ae_voices[i].active) return i;
    }
    /* All busy: steal the quietest / oldest non-looped voice */
    int best = AE_POOL_START;
    int32_t best_score = 0x7FFFFFFF;
    for (int i = AE_POOL_START; i < AE_MAX_VOICES; ++i) {
        int32_t peak = g_ae_voices[i].vol_left + g_ae_voices[i].vol_right;
        uint32_t age_u = g_ae_tick - g_ae_voices[i].start_tick;
        int32_t age = (int32_t)(age_u > 256u ? 256u : age_u);
        /* Lower score = better steal candidate (quiet & old) */
        int32_t score = (peak > 0 ? peak : 0) - age;
        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }
    return best;
}

static int ae_channel_play_internal(
    int ch, void *data, uint32_t len, int vol_l, int vol_r, int loop_flag, int double_mode, int *out_slot
) {
    if (out_slot) *out_slot = -1;
    if (ch < -1 || ch >= AE_LOGIC_CHANNELS) return ch;

    int32_t sound_id = ae_hash_get(g_ae_ptr_map, data);
    const ae_wav_data_t *wav = (data && len > 0) ? ae_get_wav_override(sound_id) : NULL;

    EnterCriticalSection(&g_ae_cs);

    int slot;
    if (ch == -1) {
        slot = ae_pick_pool_voice();
    } else if (g_ae_cfg_ext_ch && ch < AE_SPATIAL_SLOTS && loop_flag == 0 && data && len > 0) {
        /* Route one-shot SFX on gameplay channels 0..3 into extended voice pool 16..63 */
        slot = ae_pick_pool_voice();
    } else {
        /* Deterministic slot for looped sounds, ambient channels 4..7, .ADP music 10, and stops (len==0) */
        slot = ch;
    }

    ae_voice_t *v = &g_ae_voices[slot];
    memset(v, 0, sizeof(*v));
    v->logical_ch = ch;
    v->sound_id   = sound_id;
    v->vol_left   = vol_l;
    v->vol_right  = vol_r;
    v->loop_flag  = (uint8_t)loop_flag;
    v->start_tick = g_ae_tick++;

    if (!data || len == 0) {
        v->active = 0;
        LeaveCriticalSection(&g_ae_cs);
        if (out_slot) *out_slot = slot;
        return slot;
    }

    if (wav) {
        v->active       = 1;
        v->is_wav       = 1;
        v->wav          = wav;
        v->wav_pos      = 0;
        v->wav_phase_fp = 0;
    } else {
        v->active          = 1;
        v->is_wav          = 0;
        v->double_mode     = (uint8_t)(double_mode != 0 ? 1 : 0);
        v->adpcm_cur       = (const uint8_t *)data;
        v->adpcm_start     = (const uint8_t *)data;
        v->adpcm_rem       = len;
        v->adpcm_len       = len;
        v->adpcm_src_rate  = (double_mode != 0) ? (g_ae_orig_rate / 2) : g_ae_orig_rate;
        if (v->adpcm_src_rate < 4000) v->adpcm_src_rate = 11025;
        v->adpcm_prev_s    = 0;
        v->adpcm_curr_s    = 0;
        v->adpcm_phase_fp  = 0;
        v->adpcm_has_low   = 0;
    }

    LeaveCriticalSection(&g_ae_cs);
    if (out_slot) *out_slot = slot;
    return (ch == -1) ? slot : ch;
}

static int __cdecl ae_hook_channel_play(
    int ch, void *data, uint32_t len, int vol_l, int vol_r, int loop_flag, int double_mode
) {
    return ae_channel_play_internal(ch, data, len, vol_l, vol_r, loop_flag, double_mode, NULL);
}

static int __cdecl ae_hook_channel_queue_next(int ch, void *data, uint32_t len) {
    if (ch < 0 || ch >= AE_LOGIC_CHANNELS) return 1;
    EnterCriticalSection(&g_ae_cs);
    g_ae_voices[ch].next_ptr  = (const uint8_t *)data;
    g_ae_voices[ch].next_len  = len;
    g_ae_voices[ch].loop_flag = 2;
    LeaveCriticalSection(&g_ae_cs);
    return 1;
}

static void __cdecl ae_hook_play_sound_spatial(
    int ch, void *data, uint32_t len,
    int vol_l, int vol_r, int loop_flag,
    int hex_x, int hex_y
) {
    if (!data || len == 0 || len > 0x400000u) return;

    /* Safely update tracked spatial metadata only for valid slots 0..3 (fixes OOB write @ 0x5FA700!) */
    if (ch >= 0 && ch < AE_SPATIAL_SLOTS) {
        g_ae_spatial[ch].hex_x      = hex_x;
        g_ae_spatial[ch].hex_y      = hex_y;
        g_ae_spatial[ch].base_vol_l = vol_l;
        g_ae_spatial[ch].base_vol_r = vol_r;
        g_ae_spatial[ch].active     = 1;
        g_ae_spatial[ch].loop_flag  = loop_flag;
    }

    int32_t final_l = vol_l;
    int32_t final_r = vol_r;
    if (hex_x != -1 && hex_y != -1 && g_ae_cfg_stereo) {
        int32_t cx = 0, cy = 0;
        ae_get_cam_center(&cx, &cy);
        ae_calc_spatial_vol(vol_l, vol_r, hex_x - cx, hex_y - cy, &final_l, &final_r);
    }

    /* Match original global 80% scaling @ 0x0047E4B2 */
    final_l = (final_l * 80) / 100;
    final_r = (final_r * 80) / 100;

    if (g_ae_cfg_log && g_ae_log_plays < 12) {
        char lb[128];
        wsprintfA(lb, "play_spatial(ch=%d, len=%lu, vl=%d, vr=%d, loop=%d, f9cf8=0x%02X)",
                  ch, (unsigned long)len, vol_l, vol_r, loop_flag,
                  (unsigned int)(*(volatile uint8_t *)0x004F9CF8u));
        ae_log_str(lb);
        g_ae_log_plays++;
    }

    if ((*(volatile uint8_t *)0x004F9CF8u) & 0x01u) {
        int dbl = *(volatile int32_t *)0x004F99A4u;
        int actual_slot = -1;
        ae_channel_play_internal(ch, data, len, final_l, final_r, loop_flag, dbl, &actual_slot);
        /* Attach per-voice spatial coordinates so all 64 voices pan independently on camera scroll */
        if (hex_x != -1 && hex_y != -1 && loop_flag == 0 &&
            actual_slot >= 0 && actual_slot < AE_MAX_VOICES) {
            EnterCriticalSection(&g_ae_cs);
            g_ae_voices[actual_slot].spatial_active = 1;
            g_ae_voices[actual_slot].spatial_hex_x  = hex_x;
            g_ae_voices[actual_slot].spatial_hex_y  = hex_y;
            g_ae_voices[actual_slot].spatial_base_l = vol_l;
            g_ae_voices[actual_slot].spatial_base_r = vol_r;
            LeaveCriticalSection(&g_ae_cs);
        }
    }
}

/* Realtime spatial panning update across all active spatial voices (replaces 0x0049B5C2..0x0049BA98) */
void __cdecl ae_update_realtime_spatial(void) {
    int32_t cx = 0, cy = 0;
    ae_get_cam_center(&cx, &cy);

    EnterCriticalSection(&g_ae_cs);
    for (int i = 0; i < AE_MAX_VOICES; ++i) {
        ae_voice_t *v = &g_ae_voices[i];
        if (!v->active || !v->spatial_active) continue;
        if (v->loop_flag != 0) {
            v->spatial_active = 0;
            continue;
        }
        int32_t vl = 0, vr = 0;
        ae_calc_spatial_vol(
            v->spatial_base_l, v->spatial_base_r,
            v->spatial_hex_x - cx, v->spatial_hex_y - cy,
            &vl, &vr
        );
        /* Match original 0x0049B9FA ceiling (0xDC = 220) */
        if (vl > 220) vl = 220;
        if (vr > 220) vr = 220;
        v->vol_left  = vl;
        v->vol_right = vr;
    }
    LeaveCriticalSection(&g_ae_cs);
}

__attribute__((naked)) static void ae_realtime_spatial_hook_naked(void) {
    __asm__ __volatile__(
        "pushal\n\t"
        "call _ae_update_realtime_spatial\n\t"
        "popal\n\t"
        "pushl $0x0049BA99\n\t"
        "ret\n\t"
        ::: "memory"
    );
}

/* Pointer -> Sound-ID tracking hooks */
static void *__cdecl ae_hook_load_sound_by_id(int32_t sound_id, uint32_t *out_size) {
    void *ptr = g_orig_load_sound_by_id(sound_id, out_size);
    if (ptr) {
        EnterCriticalSection(&g_ae_cs);
        ae_hash_put(g_ae_ptr_map, ptr, (int32_t)(int16_t)sound_id);
        LeaveCriticalSection(&g_ae_cs);
    }
    return ptr;
}

static void __cdecl ae_hook_load_ambient_slot(int32_t slot, int32_t sound_id) {
    g_orig_load_ambient_slot(slot, sound_id);
    if (slot >= 0 && slot < 5) {
        void *ptr = ((void **)0x0054A560u)[slot];
        if (ptr) {
            EnterCriticalSection(&g_ae_cs);
            ae_hash_put(g_ae_ptr_map, ptr, sound_id);
            LeaveCriticalSection(&g_ae_cs);
        }
    }
}

/* ============================================================================
 * Patching Helpers
 * ============================================================================ */

static int ae_install_jmp(uintptr_t target_va, const uint8_t *expected, size_t exp_len, const void *hook_fn) {
    uint8_t *addr = (uint8_t *)target_va;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return 0;
    for (size_t i = 0; i < exp_len; ++i) {
        if (addr[i] != expected[i]) return 0;
    }
    DWORD old_prot = 0, dummy = 0;
    if (!VirtualProtect(addr, exp_len, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;

    int32_t rel = (int32_t)((uintptr_t)hook_fn - (target_va + 5u));
    addr[0] = 0xE9;
    addr[1] = (uint8_t)(rel & 0xFF);
    addr[2] = (uint8_t)((rel >> 8) & 0xFF);
    addr[3] = (uint8_t)((rel >> 16) & 0xFF);
    addr[4] = (uint8_t)((rel >> 24) & 0xFF);
    for (size_t i = 5; i < exp_len; ++i) addr[i] = 0x90;

    VirtualProtect(addr, exp_len, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), addr, exp_len);
    return 1;
}

static int ae_install_detour(
    uintptr_t target_va, const uint8_t *expected, size_t copy_len,
    uint8_t *tramp_buf, const void *hook_fn
) {
    uint8_t *addr = (uint8_t *)target_va;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return 0;
    for (size_t i = 0; i < copy_len; ++i) {
        if (addr[i] != expected[i]) return 0;
    }
    DWORD old_prot = 0;
    if (!VirtualProtect(tramp_buf, 16, PAGE_EXECUTE_READWRITE, &old_prot)) return 0;
    memcpy(tramp_buf, expected, copy_len);
    tramp_buf[copy_len] = 0xE9;
    int32_t back_rel = (int32_t)((target_va + copy_len) - ((uintptr_t)tramp_buf + copy_len + 5u));
    tramp_buf[copy_len + 1] = (uint8_t)(back_rel & 0xFF);
    tramp_buf[copy_len + 2] = (uint8_t)((back_rel >> 8) & 0xFF);
    tramp_buf[copy_len + 3] = (uint8_t)((back_rel >> 16) & 0xFF);
    tramp_buf[copy_len + 4] = (uint8_t)((back_rel >> 24) & 0xFF);
    FlushInstructionCache(GetCurrentProcess(), tramp_buf, copy_len + 5u);

    return ae_install_jmp(target_va, expected, copy_len, hook_fn);
}

static void ae_init_sounds_dir(const char *ini_path) {
    lstrcpyA(g_ae_sounds_dir, ".\\sounds");
    if (!ini_path) return;
    DWORD len = (DWORD)lstrlenA(ini_path);
    if (len == 0 || len >= MAX_PATH - 10) return;
    lstrcpyA(g_ae_sounds_dir, ini_path);
    char *slash = NULL;
    for (char *p = g_ae_sounds_dir; *p; ++p) {
        if (*p == '\\' || *p == '/') slash = p;
    }
    if (slash) {
        lstrcpyA(slash + 1, "sounds");
        lstrcpyA(g_ae_log_path, ini_path);
        char *lslash = NULL;
        for (char *p = g_ae_log_path; *p; ++p) {
            if (*p == '\\' || *p == '/') lslash = p;
        }
        if (lslash) lstrcpyA(lslash + 1, "dw1_audio.log");
    }
}

void audio_engine_init(const char *ini_path) {
    ae_init_pan_lut();
    ae_init_sounds_dir(ini_path);

    g_ae_cfg_upgrade   = GetPrivateProfileIntA("Audio", "AudioEngineUpgrade", 1, ini_path) != 0;
    g_ae_cfg_wav       = GetPrivateProfileIntA("Audio", "WavOverridesAktiv", 1, ini_path) != 0;
    g_ae_cfg_ext_ch    = GetPrivateProfileIntA("Audio", "ErweiterteKanaele", 1, ini_path) != 0;
    g_ae_cfg_stereo    = GetPrivateProfileIntA("Audio", "VerbessertesStereo", 1, ini_path) != 0;
    g_ae_cfg_44k       = GetPrivateProfileIntA("Audio", "Ausgabe44kHz", 1, ini_path) != 0;
    g_ae_cfg_slot6_fix = GetPrivateProfileIntA("Audio", "UnitSlot6BugBeheben", 1, ini_path) != 0;
    g_ae_cfg_log       = GetPrivateProfileIntA("Audio", "LogAktiv", 0, ini_path) != 0;
    if (g_ae_cfg_log) ae_log_str("=== audio_engine_init ===");

    /* Bugfix: Copy-paste check @ 0x0043C12E checks slot 7 (0x5C91F4) instead of slot 6 (0x5C91F0) */
    if (g_ae_cfg_slot6_fix) {
        static const uint8_t slot6_exp[8] = {
            0x83, 0xBC, 0x80, 0xF4, 0x91, 0x5C, 0x00, 0x00
        };
        uint8_t *s6 = (uint8_t *)0x0043C12Eu;
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery(s6, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT) {
            int ok = 1;
            for (int i = 0; i < 8; ++i) {
                if (s6[i] != slot6_exp[i]) { ok = 0; break; }
            }
            DWORD old_prot = 0, dummy = 0;
            if (ok && VirtualProtect(s6 + 3, 1, PAGE_EXECUTE_READWRITE, &old_prot)) {
                s6[3] = 0xF0; /* 0x005C91F0 = slot 6 */
                VirtualProtect(s6 + 3, 1, old_prot, &dummy);
                FlushInstructionCache(GetCurrentProcess(), s6, 8);
            }
        }
    }

    if (!g_ae_cfg_upgrade) return;

    if (!g_ae_cs_ready) {
        InitializeCriticalSection(&g_ae_cs);
        g_ae_cs_ready = 1;
    }

    /* Install Pointer -> Sound-ID tracking detours */
    static const uint8_t load_snd_exp[9] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x53, 0x56, 0x57 };
    if (ae_install_detour(0x0047DBDAu, load_snd_exp, 9, g_tramp_load_snd, (const void *)&ae_hook_load_sound_by_id)) {
        g_orig_load_sound_by_id = (fn_dw1_load_sound_by_id)(uintptr_t)g_tramp_load_snd;
    }
    static const uint8_t load_amb_exp[9] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14, 0x53, 0x56, 0x57 };
    if (ae_install_detour(0x004BA7C6u, load_amb_exp, 9, g_tramp_load_amb, (const void *)&ae_hook_load_ambient_slot)) {
        g_orig_load_ambient_slot = (fn_dw1_load_ambient_slot)(uintptr_t)g_tramp_load_amb;
    }

    /* Install low-level mixer / waveOut hooks (exact prologs verified via objdump) */
    static const uint8_t pro_9_18[9] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x18, 0x53, 0x56, 0x57 };
    static const uint8_t pro_9_04[9] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04, 0x53, 0x56, 0x57 };
    static const uint8_t pro_9_10[9] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10, 0x53, 0x56, 0x57 };
    static const uint8_t pro_9_28[9] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x28, 0x53, 0x56, 0x57 };
    static const uint8_t pro_6[6]    = { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57 };

    ae_install_jmp(0x004BF84Au, pro_9_18, 9, (const void *)&ae_hook_audio_init);
    ae_install_jmp(0x004BF9B0u, pro_9_04, 9, (const void *)&ae_hook_audio_close);
    ae_install_jmp(0x004BFA38u, pro_9_04, 9, (const void *)&ae_hook_audio_start);
    ae_install_jmp(0x004BFB00u, pro_6,    6, (const void *)&ae_hook_channel_stop);
    ae_install_jmp(0x004BFB84u, pro_6,    6, (const void *)&ae_hook_channel_get_remaining);
    ae_install_jmp(0x004BFBB9u, pro_6,    6, (const void *)&ae_hook_channel_get_loop_flag);
    ae_install_jmp(0x004BFBEEu, pro_6,    6, (const void *)&ae_hook_channel_set_volume);
    ae_install_jmp(0x004BFC31u, pro_9_10, 9, (const void *)&ae_hook_channel_play);
    ae_install_jmp(0x004BFD11u, pro_6,    6, (const void *)&ae_hook_channel_queue_next);
    ae_install_jmp(0x0047E083u, pro_9_28, 9, (const void *)&ae_hook_play_sound_spatial);

    /* Optional improved realtime spatial panning loop @ 0x0049B5C2..0x0049BA99 */
    if (g_ae_cfg_stereo) {
        static const uint8_t rt_exp[12] = {
            0xB9, 0x38, 0x00, 0x00, 0x00,             /* mov ecx, 0x38 */
            0x0F, 0xBF, 0x05, 0xE0, 0x97, 0x4F, 0x00  /* movsx eax, word ptr [0x004F97E0] */
        };
        ae_install_jmp(0x0049B5C2u, rt_exp, 12, (const void *)&ae_realtime_spatial_hook_naked);
    }
}

void audio_engine_shutdown(void) {
    ae_hook_audio_close();
    if (g_ae_cs_ready) {
        EnterCriticalSection(&g_ae_cs);
        for (int32_t i = 0; i < g_ae_wav_count; ++i) {
            if (g_ae_wav_cache[i].pcm) {
                ae_heap_free(g_ae_wav_cache[i].pcm);
                g_ae_wav_cache[i].pcm = NULL;
            }
        }
        g_ae_wav_count = 0;
        LeaveCriticalSection(&g_ae_cs);
        DeleteCriticalSection(&g_ae_cs);
        g_ae_cs_ready = 0;
    }
}

#endif /* _WIN32 */
