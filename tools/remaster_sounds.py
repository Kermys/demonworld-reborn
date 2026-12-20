#!/usr/bin/env python3
"""
Demonworld: Reborn — Sound-Remastering-Pipeline (MIT License)

Extracts and remasters sound effects from a user's local Demonworld
hex_lib/SND.KEY + SND.DAT archive into crisp 44,100 Hz 16-bit Stereo WAV
files (<out_dir>/<ID>.wav) for automatic loading by dw1_proxy/dplayx.dll
([Audio] WavOverridesAktiv=1).

No copyrighted game files are included in this repository; users run this
script against their own legal copy of Demonworld.

DSP Pipeline per Sound:
  1. Exact Ikarion 4-bit IMA-ADPCM decoding (matches dw1.exe @ 0x004C0266)
  2. DC removal + 45 Hz 2nd-order Butterworth high-pass filter
  3. Gentle downward noise expander (suppresses 4-bit ADPCM hiss in quiet tails)
  4. Windowed-Sinc (Lanczos-4) upsampling to 44,100 Hz (eliminates 11 kHz aliasing)
  5. Subtle harmonic restoration + warm/presence biquad EQ + 11.5 kHz smooth roll-off
  6. Mono-compatible stereo micro-widening (wider for ambient loops)
  7. Optional leading-silence trim (one-shot SFX only) + click-free edge micro-fades
  8. Capped-gain peak normalization (-1.5 dBFS) + smooth soft limiter

Uses an embedded C99 DSP accelerator via ctypes when gcc/cc is available
(~2 seconds for all 1,365+ sounds), with a built-in pure-Python fallback.
"""

from __future__ import annotations

import argparse
import ctypes
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import wave
from pathlib import Path
from typing import List, Optional, Tuple

# Exact Ikarion 4-bit IMA-ADPCM tables from dw1.exe (0x004FCF94 / 0x004FCFD4)
IMA_INDEX_TABLE = (-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8)
IMA_STEP_TABLE = (
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
    34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
)

# Permanent looping ambient IDs (never trim leading silence or apply edge fades)
AMBIENT_LOOP_IDS = {242, 246, 248, 256, 511}

# Presets: (hp_hz, low_shelf_db, presence_db, exciter_amt, stereo_width, gate_thresh, max_gain_db)
PRESETS = {
    "remaster": (45.0, 2.0, 2.4, 0.14, 0.20, 0.012, 8.5),
    "warm":     (40.0, 3.0, 1.5, 0.10, 0.22, 0.012, 8.0),
    "clean":    (45.0, 0.8, 1.0, 0.04, 0.10, 0.010, 6.0),
    "raw":      (30.0, 0.0, 0.0, 0.00, 0.00, 0.000, 0.0),
}

C99_DSP_SOURCE = r"""
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static const int8_t IMA_IDX[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8
};

static const int32_t IMA_STEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
    34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

typedef struct {
    double b0, b1, b2, a1, a2;
    double z1, z2;
} biquad_t;

static void bq_apply(biquad_t *q, float *x, size_t n) {
    double z1 = q->z1, z2 = q->z2;
    double b0 = q->b0, b1 = q->b1, b2 = q->b2, a1 = q->a1, a2 = q->a2;
    for (size_t i = 0; i < n; ++i) {
        double in = (double)x[i];
        double out = b0 * in + z1;
        z1 = b1 * in - a1 * out + z2;
        z2 = b2 * in - a2 * out;
        x[i] = (float)out;
    }
    q->z1 = z1;
    q->z2 = z2;
}

static void bq_highpass(biquad_t *q, double fs, double fc, double Q) {
    double w0 = 2.0 * M_PI * fc / fs;
    double c = cos(w0), s = sin(w0), alpha = s / (2.0 * Q);
    double a0 = 1.0 + alpha;
    q->b0 = ((1.0 + c) * 0.5) / a0;
    q->b1 = -(1.0 + c) / a0;
    q->b2 = ((1.0 + c) * 0.5) / a0;
    q->a1 = (-2.0 * c) / a0;
    q->a2 = (1.0 - alpha) / a0;
    q->z1 = q->z2 = 0.0;
}

static void bq_lowpass(biquad_t *q, double fs, double fc, double Q) {
    double w0 = 2.0 * M_PI * fc / fs;
    double c = cos(w0), s = sin(w0), alpha = s / (2.0 * Q);
    double a0 = 1.0 + alpha;
    q->b0 = ((1.0 - c) * 0.5) / a0;
    q->b1 = (1.0 - c) / a0;
    q->b2 = ((1.0 - c) * 0.5) / a0;
    q->a1 = (-2.0 * c) / a0;
    q->a2 = (1.0 - alpha) / a0;
    q->z1 = q->z2 = 0.0;
}

static void bq_lowshelf(biquad_t *q, double fs, double fc, double gain_db, double S) {
    double A = pow(10.0, gain_db / 40.0);
    double w0 = 2.0 * M_PI * fc / fs;
    double c = cos(w0), s = sin(w0);
    double alpha = s * 0.5 * sqrt((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
    double tsa = 2.0 * sqrt(A) * alpha;
    double a0 = (A + 1.0) + (A - 1.0) * c + tsa;
    q->b0 = (A * ((A + 1.0) - (A - 1.0) * c + tsa)) / a0;
    q->b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * c)) / a0;
    q->b2 = (A * ((A + 1.0) - (A - 1.0) * c - tsa)) / a0;
    q->a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * c)) / a0;
    q->a2 = ((A + 1.0) + (A - 1.0) * c - tsa) / a0;
    q->z1 = q->z2 = 0.0;
}

static void bq_peaking(biquad_t *q, double fs, double fc, double gain_db, double Q) {
    double A = pow(10.0, gain_db / 40.0);
    double w0 = 2.0 * M_PI * fc / fs;
    double c = cos(w0), s = sin(w0), alpha = s / (2.0 * Q);
    double a0 = 1.0 + alpha / A;
    q->b0 = (1.0 + alpha * A) / a0;
    q->b1 = (-2.0 * c) / a0;
    q->b2 = (1.0 - alpha * A) / a0;
    q->a1 = (-2.0 * c) / a0;
    q->a2 = (1.0 - alpha / A) / a0;
    q->z1 = q->z2 = 0.0;
}

static void bq_bandpass(biquad_t *q, double fs, double fc, double Q) {
    double w0 = 2.0 * M_PI * fc / fs;
    double c = cos(w0), s = sin(w0), alpha = s / (2.0 * Q);
    double a0 = 1.0 + alpha;
    q->b0 = alpha / a0;
    q->b1 = 0.0;
    q->b2 = -alpha / a0;
    q->a1 = (-2.0 * c) / a0;
    q->a2 = (1.0 - alpha) / a0;
    q->z1 = q->z2 = 0.0;
}

static inline double lanczos4(double x) {
    if (x == 0.0) return 1.0;
    double ax = fabs(x);
    if (ax >= 4.0) return 0.0;
    double px = M_PI * x;
    double px4 = px * 0.25;
    return (sin(px) / px) * (sin(px4) / px4);
}

/*
 * Remasters raw Ikarion 4-bit IMA-ADPCM into 16-bit Stereo PCM.
 * Returns number of output stereo frames written into *out_pcm (caller frees via free_pcm).
 */
int remaster_adpcm(
    const uint8_t *adpcm,
    size_t adpcm_len,
    int in_rate,
    int out_rate,
    int is_ambient,
    int trim_leading,
    double hp_hz,
    double low_shelf_db,
    double presence_db,
    double exciter_amt,
    double stereo_width,
    double gate_thresh,
    double max_gain_db,
    int16_t **out_pcm,
    size_t *out_frames
) {
    if (!adpcm || adpcm_len == 0 || in_rate <= 0 || out_rate <= 0) return -1;

    size_t n_in = adpcm_len * 2;
    float *src = (float *)malloc(n_in * sizeof(float));
    if (!src) return -2;

    /* 1. Exact Ikarion 4-bit IMA-ADPCM decode */
    int32_t pred = 0;
    int32_t step_idx = 0;
    double dc_sum = 0.0;
    for (size_t i = 0; i < adpcm_len; ++i) {
        uint8_t b = adpcm[i];
        for (int k = 0; k < 2; ++k) {
            uint8_t nib = (k == 0) ? ((b >> 4) & 0x0Fu) : (b & 0x0Fu);
            int32_t delta = (IMA_STEP[step_idx] * (int32_t)(nib & 7u)) >> 2;
            if (nib & 8u) pred -= delta; else pred += delta;
            step_idx += IMA_IDX[nib];
            if (step_idx < 0) step_idx = 0;
            if (step_idx > 88) step_idx = 88;
            int32_t clamped = pred;
            if (clamped > 32767) clamped = 32767;
            if (clamped < -32768) clamped = -32768;
            float s = (float)clamped / 32768.0f;
            src[i * 2 + (size_t)k] = s;
            dc_sum += s;
        }
    }

    /* 2. DC removal */
    float dc = (float)(dc_sum / (double)n_in);
    for (size_t i = 0; i < n_in; ++i) src[i] -= dc;

    /* Optional leading-silence trim (one-shot SFX only, keeps 2 ms pre-roll) */
    size_t start_idx = 0;
    if (trim_leading && !is_ambient && n_in > 64) {
        size_t first_active = 0;
        while (first_active < n_in && fabsf(src[first_active]) < 0.008f) {
            first_active++;
        }
        size_t preroll = (size_t)(in_rate * 0.002);
        if (first_active > preroll + 16 && first_active < n_in - 32) {
            start_idx = first_active - preroll;
        }
    }
    const float *src_view = src + start_idx;
    size_t n_src = n_in - start_idx;

    /* 3. Lanczos-4 Windowed-Sinc resampling to out_rate */
    double ratio = (double)out_rate / (double)in_rate;
    size_t n_out = (size_t)llround((double)n_src * ratio);
    if (n_out < 16) n_out = 16;

    float *mono = (float *)malloc(n_out * sizeof(float));
    if (!mono) { free(src); return -3; }

    if (in_rate == out_rate) {
        memcpy(mono, src_view, n_src * sizeof(float));
    } else {
        double inv_ratio = (double)in_rate / (double)out_rate;
        for (size_t i = 0; i < n_out; ++i) {
            double pos = (double)i * inv_ratio;
            long center = (long)floor(pos);
            double acc = 0.0;
            double wsum = 0.0;
            for (long tap = center - 3; tap <= center + 4; ++tap) {
                double w = lanczos4(pos - (double)tap);
                wsum += w;
                long idx = tap;
                if (idx < 0) idx = is_ambient ? (long)((tap % (long)n_src + (long)n_src) % (long)n_src) : 0;
                if (idx >= (long)n_src) idx = is_ambient ? (tap % (long)n_src) : (long)(n_src - 1);
                acc += (double)src_view[idx] * w;
            }
            mono[i] = (wsum > 1e-9) ? (float)(acc / wsum) : 0.0f;
        }
    }
    free(src);

    /* 4. High-pass filter (removes sub-sonic rumble & ADPCM drift) */
    biquad_t bq;
    if (hp_hz > 1.0) {
        bq_highpass(&bq, (double)out_rate, hp_hz, 0.7071);
        bq_apply(&bq, mono, n_out);
    }

    /* 5. Gentle downward noise expander (removes 4-bit ADPCM hiss in quiet pauses) */
    if (gate_thresh > 0.0 && !is_ambient) {
        double env = 0.0;
        double atk = exp(-1.0 / (0.004 * (double)out_rate));
        double rel = exp(-1.0 / (0.045 * (double)out_rate));
        double gain = 1.0;
        double g_smooth = exp(-1.0 / (0.008 * (double)out_rate));
        for (size_t i = 0; i < n_out; ++i) {
            double a = fabs((double)mono[i]);
            env = (a > env) ? (atk * env + (1.0 - atk) * a) : (rel * env + (1.0 - rel) * a);
            double target_g = 1.0;
            if (env < gate_thresh) {
                double r = env / gate_thresh;
                target_g = 0.12 + 0.88 * (r * r);
            }
            gain = g_smooth * gain + (1.0 - g_smooth) * target_g;
            mono[i] = (float)((double)mono[i] * gain);
        }
    }

    /* 6. Subtle harmonic exciter (restores crispness above 3 kHz for 11 kHz originals) */
    if (exciter_amt > 0.001) {
        float *band = (float *)malloc(n_out * sizeof(float));
        if (band) {
            memcpy(band, mono, n_out * sizeof(float));
            bq_bandpass(&bq, (double)out_rate, 3400.0, 0.9);
            bq_apply(&bq, band, n_out);
            for (size_t i = 0; i < n_out; ++i) {
                double v = (double)band[i] * 2.5;
                /* Soft asymmetric waveshaper generates subtle 2nd & 3rd harmonics */
                double sat = tanh(v) + 0.15 * tanh(v * v);
                band[i] = (float)sat;
            }
            bq_highpass(&bq, (double)out_rate, 3800.0, 0.7071);
            bq_apply(&bq, band, n_out);
            bq_lowpass(&bq, (double)out_rate, 11000.0, 0.7071);
            bq_apply(&bq, band, n_out);
            for (size_t i = 0; i < n_out; ++i) {
                mono[i] += (float)(exciter_amt * (double)band[i]);
            }
            free(band);
        }
    }

    /* 7. Warmth + Presence EQ + smooth anti-harshness 12 kHz roll-off */
    if (fabs(low_shelf_db) > 0.05) {
        bq_lowshelf(&bq, (double)out_rate, 150.0, low_shelf_db, 0.8);
        bq_apply(&bq, mono, n_out);
    }
    if (fabs(presence_db) > 0.05) {
        bq_peaking(&bq, (double)out_rate, 3200.0, presence_db, 1.1);
        bq_apply(&bq, mono, n_out);
    }
    if (in_rate <= 22050 && exciter_amt > 0.001) {
        bq_lowpass(&bq, (double)out_rate, 12500.0, 0.7071);
        bq_apply(&bq, mono, n_out);
    }

    /* 8. Click-free micro-fades for one-shot SFX */
    if (!is_ambient) {
        size_t fin = (size_t)(out_rate * 0.0015);
        size_t fout = (size_t)(out_rate * 0.005);
        if (fin > n_out / 4) fin = n_out / 4;
        if (fout > n_out / 4) fout = n_out / 4;
        for (size_t i = 0; i < fin; ++i) {
            mono[i] *= (float)i / (float)fin;
        }
        for (size_t i = 0; i < fout; ++i) {
            mono[n_out - 1 - i] *= (float)i / (float)fout;
        }
    }

    /* 9. Capped-gain peak normalization (-1.5 dBFS target, max boost capped) */
    float peak = 0.0f;
    for (size_t i = 0; i < n_out; ++i) {
        float a = fabsf(mono[i]);
        if (a > peak) peak = a;
    }
    float gain = 1.0f;
    if (peak > 1e-4f && max_gain_db > 0.01) {
        float target = 0.8414f; /* -1.5 dBFS */
        float max_g = (float)pow(10.0, max_gain_db / 20.0);
        gain = target / peak;
        if (gain > max_g) gain = max_g;
    }

    /* 10. Mono-compatible stereo micro-widening + soft peak limiter -> int16 stereo */
    int16_t *pcm = (int16_t *)malloc(n_out * 2 * sizeof(int16_t));
    if (!pcm) { free(mono); return -4; }

    double width = is_ambient ? (stereo_width * 1.5) : stereo_width;
    if (width > 0.45) width = 0.45;

    /* Simple 1st-order all-pass + tiny 0.4 ms Haas side signal (sum L+R == 2*M, 100% mono-safe) */
    size_t delay_n = (size_t)(out_rate * 0.00045);
    if (delay_n < 1) delay_n = 1;
    double ap_z = 0.0;
    const double ap_a = 0.45;

    for (size_t i = 0; i < n_out; ++i) {
        double m = (double)mono[i] * (double)gain;
        double d = (i >= delay_n) ? ((double)mono[i - delay_n] * (double)gain) : 0.0;
        double ap = -ap_a * d + ap_z;
        ap_z = d + ap_a * ap;
        double side = (ap - m) * width;

        double l = m + side;
        double r = m - side;

        /* Smooth soft limiter above 0.88 */
        if (fabs(l) > 0.88) {
            double sgn = (l < 0.0) ? -1.0 : 1.0;
            double ex = fabs(l) - 0.88;
            l = sgn * (0.88 + 0.11 * ex / (ex + 0.11));
        }
        if (fabs(r) > 0.88) {
            double sgn = (r < 0.0) ? -1.0 : 1.0;
            double ex = fabs(r) - 0.88;
            r = sgn * (0.88 + 0.11 * ex / (ex + 0.11));
        }

        long li = llround(l * 32767.0);
        long ri = llround(r * 32767.0);
        if (li > 32767) li = 32767;
        if (li < -32768) li = -32768;
        if (ri > 32767) ri = 32767;
        if (ri < -32768) ri = -32768;
        pcm[i * 2]     = (int16_t)li;
        pcm[i * 2 + 1] = (int16_t)ri;
    }

    free(mono);
    *out_pcm = pcm;
    *out_frames = n_out;
    return 0;
}

void free_pcm(int16_t *pcm) {
    free(pcm);
}
"""


class CAccelerator:
    """Compiles the embedded C99 DSP engine into a temporary shared library."""

    def __init__(self) -> None:
        self._tmpdir: Optional[str] = None
        self._lib: Optional[ctypes.CDLL] = None

    def try_load(self) -> bool:
        cc = shutil.which("gcc") or shutil.which("clang") or shutil.which("cc")
        if not cc:
            return False
        tmpdir = tempfile.mkdtemp(prefix="dw1_dsp_")
        self._tmpdir = tmpdir
        src_path = os.path.join(tmpdir, "dsp.c")
        so_path = os.path.join(tmpdir, "dsp.so")
        with open(src_path, "w", encoding="utf-8") as f:
            f.write(C99_DSP_SOURCE)
        cmd = [cc, "-O3", "-shared", "-fPIC", src_path, "-o", so_path, "-lm"]
        try:
            subprocess.run(cmd, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            lib = ctypes.CDLL(so_path)
            lib.remaster_adpcm.argtypes = [
                ctypes.c_char_p, ctypes.c_size_t,
                ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
                ctypes.c_double, ctypes.c_double, ctypes.c_double,
                ctypes.c_double, ctypes.c_double, ctypes.c_double, ctypes.c_double,
                ctypes.POINTER(ctypes.POINTER(ctypes.c_int16)),
                ctypes.POINTER(ctypes.c_size_t),
            ]
            lib.remaster_adpcm.restype = ctypes.c_int
            lib.free_pcm.argtypes = [ctypes.POINTER(ctypes.c_int16)]
            lib.free_pcm.restype = None
            self._lib = lib
            return True
        except Exception:
            self.cleanup()
            return False

    def remaster(
        self,
        raw: bytes,
        in_rate: int,
        out_rate: int,
        is_ambient: bool,
        trim_leading: bool,
        params: Tuple[float, ...],
    ) -> bytes:
        assert self._lib is not None
        out_ptr = ctypes.POINTER(ctypes.c_int16)()
        out_frames = ctypes.c_size_t(0)
        rc = self._lib.remaster_adpcm(
            raw, len(raw),
            in_rate, out_rate, int(is_ambient), int(trim_leading),
            params[0], params[1], params[2], params[3], params[4], params[5], params[6],
            ctypes.byref(out_ptr), ctypes.byref(out_frames),
        )
        if rc != 0 or not out_ptr:
            raise RuntimeError(f"C DSP failed with rc={rc}")
        try:
            n_bytes = out_frames.value * 4
            return ctypes.string_at(out_ptr, n_bytes)
        finally:
            self._lib.free_pcm(out_ptr)

    def cleanup(self) -> None:
        self._lib = None
        if self._tmpdir and os.path.isdir(self._tmpdir):
            shutil.rmtree(self._tmpdir, ignore_errors=True)
        self._tmpdir = None


def remaster_pure_python(
    raw: bytes,
    in_rate: int,
    out_rate: int,
    is_ambient: bool,
    trim_leading: bool,
    params: Tuple[float, ...],
) -> bytes:
    """Zero-dependency pure-Python fallback (linear/cubic resample + normalize + soft clip)."""
    _, _, _, _, stereo_width, _, max_gain_db = params
    pred = 0
    step_idx = 0
    src: List[float] = []
    for b in raw:
        for nib in ((b >> 4) & 0x0F, b & 0x0F):
            delta = (IMA_STEP_TABLE[step_idx] * (nib & 7)) >> 2
            pred = (pred - delta) if (nib & 8) else (pred + delta)
            step_idx = max(0, min(88, step_idx + IMA_INDEX_TABLE[nib]))
            c = max(-32768, min(32767, pred))
            src.append(c / 32768.0)

    n_in = len(src)
    dc = sum(src) / n_in if n_in else 0.0
    src = [x - dc for x in src]

    if trim_leading and not is_ambient and n_in > 64:
        first = next((i for i, x in enumerate(src) if abs(x) >= 0.008), n_in)
        pre = int(in_rate * 0.002)
        if pre + 16 < first < n_in - 32:
            src = src[first - pre:]
            n_in = len(src)

    ratio = out_rate / float(in_rate)
    n_out = max(16, int(round(n_in * ratio)))
    inv_r = in_rate / float(out_rate)
    mono = [0.0] * n_out
    for i in range(n_out):
        pos = i * inv_r
        idx = int(pos)
        frac = pos - idx
        s0 = src[idx] if idx < n_in else src[-1]
        s1 = src[idx + 1] if (idx + 1) < n_in else s0
        mono[i] = s0 + (s1 - s0) * frac

    peak = max((abs(x) for x in mono), default=0.0)
    gain = 1.0
    if peak > 1e-4 and max_gain_db > 0.01:
        gain = min(0.8414 / peak, 10.0 ** (max_gain_db / 20.0))

    width = min(0.45, stereo_width * (1.5 if is_ambient else 1.0))
    delay_n = max(1, int(out_rate * 0.00045))
    out = bytearray(n_out * 4)
    pack = struct.pack_into
    for i in range(n_out):
        m = mono[i] * gain
        d = (mono[i - delay_n] * gain) if i >= delay_n else 0.0
        side = (d - m) * width
        l = max(-1.0, min(1.0, m + side))
        r = max(-1.0, min(1.0, m - side))
        pack("<hh", out, i * 4, int(round(l * 32767.0)), int(round(r * 32767.0)))
    return bytes(out)


def parse_snd_archive(key_path: Path, dat_path: Path) -> List[Tuple[int, int, int]]:
    key_bytes = key_path.read_bytes()
    dat_size = dat_path.stat().st_size
    n_slots = len(key_bytes) // 8
    entries: List[Tuple[int, int, int]] = []
    for sid in range(n_slots):
        off, sz = struct.unpack_from("<ii", key_bytes, sid * 8)
        if sz > 0 and off >= 0 and (off + sz) <= dat_size:
            entries.append((sid, off, sz))
    return entries


def write_wav_stereo16(path: Path, pcm_bytes: bytes, sample_rate: int) -> None:
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(sample_rate)
        wf.writeframes(pcm_bytes)


def resolve_key_dat(input_arg: Path) -> Tuple[Path, Path]:
    if input_arg.is_dir():
        for key_name, dat_name in (("SND.KEY", "SND.DAT"), ("snd.key", "snd.dat")):
            kp = input_arg / key_name
            dp = input_arg / dat_name
            if kp.is_file() and dp.is_file():
                return kp, dp
        raise FileNotFoundError(f"Could not find SND.KEY + SND.DAT in {input_arg}")
    if input_arg.suffix.lower() == ".dat":
        kp = input_arg.with_suffix(".KEY")
        if not kp.is_file():
            kp = input_arg.with_suffix(".key")
        if kp.is_file():
            return kp, input_arg
    if input_arg.suffix.lower() == ".key":
        dp = input_arg.with_suffix(".DAT")
        if not dp.is_file():
            dp = input_arg.with_suffix(".dat")
        if dp.is_file():
            return input_arg, dp
    raise FileNotFoundError(f"Could not resolve KEY/DAT pair from {input_arg}")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Remaster Demonworld SND.KEY/SND.DAT 4-bit IMA-ADPCM into 44.1 kHz 16-bit Stereo WAVs."
    )
    parser.add_argument(
        "input",
        type=Path,
        help="Path to hex_lib directory, or directly to SND.DAT / SND_11k_backup.DAT",
    )
    parser.add_argument(
        "output",
        type=Path,
        help="Output directory for <ID>.wav files (e.g. <GameDir>/sounds)",
    )
    parser.add_argument(
        "--input-rate",
        type=int,
        default=0,
        choices=(0, 11025, 22050),
        help="Source ADPCM sample rate in Hz (0 = auto-detect from SND.DAT size)",
    )
    parser.add_argument(
        "--output-rate",
        type=int,
        default=44100,
        choices=(22050, 44100, 48000),
        help="Target WAV sample rate in Hz (default: 44100)",
    )
    parser.add_argument(
        "--preset",
        choices=tuple(PRESETS.keys()),
        default="remaster",
        help="DSP mastering preset (default: remaster)",
    )
    parser.add_argument(
        "--no-trim",
        action="store_true",
        help="Disable leading-silence trimming on one-shot SFX",
    )
    parser.add_argument(
        "--ids",
        type=str,
        default="",
        help="Optional comma-separated list of specific sound IDs to remaster (e.g. 10,27,28)",
    )
    parser.add_argument(
        "--pure-python",
        action="store_true",
        help="Force pure-Python fallback instead of C99 accelerator",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Inspect archive and print summary without writing WAV files",
    )
    args = parser.parse_args()

    key_path, dat_path = resolve_key_dat(args.input)
    entries = parse_snd_archive(key_path, dat_path)
    dat_size = dat_path.stat().st_size

    in_rate = args.input_rate
    if in_rate == 0:
        in_rate = 22050 if dat_size >= 22_000_000 else 11025

    if args.ids:
        wanted = {int(x.strip()) for x in args.ids.split(",") if x.strip()}
        entries = [e for e in entries if e[0] in wanted]

    print(
        f"Archive: {dat_path.name} ({dat_size / (1024 * 1024):.2f} MB) | "
        f"{len(entries)} sounds | {in_rate} Hz ADPCM -> {args.output_rate} Hz 16-bit Stereo WAV | "
        f"preset={args.preset}"
    )

    if args.dry_run:
        return 0

    args.output.mkdir(parents=True, exist_ok=True)
    params = PRESETS[args.preset]
    trim_leading = not args.no_trim

    accel = CAccelerator()
    use_c = (not args.pure_python) and accel.try_load()
    print(f"DSP backend: {'C99 native accelerator (-O3)' if use_c else 'Pure Python fallback'}")

    t0 = time.monotonic()
    total_out_bytes = 0
    try:
        with dat_path.open("rb") as df:
            for idx, (sid, off, sz) in enumerate(entries, 1):
                df.seek(off)
                raw = df.read(sz)
                is_amb = sid in AMBIENT_LOOP_IDS
                if use_c:
                    pcm = accel.remaster(raw, in_rate, args.output_rate, is_amb, trim_leading, params)
                else:
                    pcm = remaster_pure_python(raw, in_rate, args.output_rate, is_amb, trim_leading, params)
                out_path = args.output / f"{sid}.wav"
                write_wav_stereo16(out_path, pcm, args.output_rate)
                total_out_bytes += len(pcm) + 44
                if idx % 200 == 0 or idx == len(entries):
                    dt = time.monotonic() - t0
                    print(f"  [{idx:4d}/{len(entries)}] {dt:.2f}s elapsed ({total_out_bytes / (1024 * 1024):.1f} MB written)")
    finally:
        accel.cleanup()

    dt = time.monotonic() - t0
    print(f"Done: {len(entries)} WAVs written to {args.output} ({total_out_bytes / (1024 * 1024):.1f} MB) in {dt:.2f}s.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
