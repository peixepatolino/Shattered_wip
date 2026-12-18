#include "audio.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define AUDIO_FREQ 22050
#define MAX_VOICES 6

typedef struct {
    int16_t *samples;
    int length;
} SoundClip;

typedef struct {
    int clip_id;
    int pos;
    int active;
} Voice;

static SoundClip g_clips[SFX_COUNT];
static Voice g_voices[MAX_VOICES];
static SDL_AudioDeviceID g_dev = 0;

static void audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    int16_t *out = (int16_t *)stream;
    int count = len / (int)sizeof(int16_t);
    memset(out, 0, (size_t)len);

    for (int v = 0; v < MAX_VOICES; v++) {
        if (!g_voices[v].active) continue;
        SoundClip *c = &g_clips[g_voices[v].clip_id];
        if (!c->samples) { g_voices[v].active = 0; continue; }
        for (int i = 0; i < count; i++) {
            if (g_voices[v].pos >= c->length) {
                g_voices[v].active = 0;
                break;
            }
            int mixed = (int)out[i] + (int)c->samples[g_voices[v].pos++];
            if (mixed > 32767) mixed = 32767;
            if (mixed < -32768) mixed = -32768;
            out[i] = (int16_t)mixed;
        }
    }
}

static void synth_clip(SfxId id) {
    int dur_ms = 220;
    if (id == SFX_CANNON) dur_ms = 360;
    else if (id == SFX_LEVELUP) dur_ms = 450;
    else if (id == SFX_SWORD) dur_ms = 140;

    int len = (AUDIO_FREQ * dur_ms) / 1000;
    int16_t *buf = (int16_t *)malloc((size_t)len * sizeof(int16_t));
    if (!buf) return;

    uint32_t rng = 1234567u + (uint32_t)id * 997u;
    for (int i = 0; i < len; i++) {
        float t = (float)i / (float)AUDIO_FREQ;
        float env = 1.0f - ((float)i / (float)len);
        rng = rng * 1664525u + 1013904223u;
        float noise = ((float)((rng >> 16) & 0xFFFF) / 32768.0f) - 1.0f;
        float sample = 0.0f;

        switch (id) {
            case SFX_CANNON:
                sample = (noise * 0.7f + sinf(6.2831f * (90.0f - t * 140.0f) * t) * 0.6f) * env * env;
                break;
            case SFX_SWORD:
                sample = (noise * 0.4f + sinf(6.2831f * (800.0f + t * 1200.0f) * t) * 0.5f) * env;
                break;
            case SFX_FLINTLOCK:
                sample = (noise * 0.9f + sinf(6.2831f * 240.0f * t) * 0.3f) * env * env * env;
                break;
            case SFX_COIN: {
                float f = (t < 0.08f) ? 987.7f : 1318.5f;
                sample = sinf(6.2831f * f * t) * env * 0.6f;
                break;
            }
            case SFX_DIG:
                sample = noise * sinf(6.2831f * 16.0f * t) * env * 0.5f;
                break;
            case SFX_LEVELUP: {
                float f = (t < 0.15f) ? 523.25f : ((t < 0.30f) ? 659.25f : 783.99f);
                sample = sinf(6.2831f * f * t) * env * 0.65f;
                break;
            }
            default:
                sample = (noise * 0.5f + sinf(6.2831f * 150.0f * t) * 0.5f) * env;
                break;
        }
        buf[i] = (int16_t)(sample * 14000.0f);
    }
    g_clips[id].samples = buf;
    g_clips[id].length = len;
}

static void try_load_wav(SfxId id, const char *path) {
    SDL_AudioSpec wav_spec;
    Uint8 *wav_buf = NULL;
    Uint32 wav_len = 0;
    if (SDL_LoadWAV(path, &wav_spec, &wav_buf, &wav_len) != NULL) {
        SDL_AudioCVT cvt;
        if (SDL_BuildAudioCVT(&cvt, wav_spec.format, wav_spec.channels, wav_spec.freq,
                              AUDIO_S16LSB, 1, AUDIO_FREQ) >= 0) {
            cvt.len = (int)wav_len;
            cvt.buf = (Uint8 *)malloc((size_t)(wav_len * (Uint32)cvt.len_mult));
            if (cvt.buf) {
                memcpy(cvt.buf, wav_buf, wav_len);
                SDL_ConvertAudio(&cvt);
                g_clips[id].samples = (int16_t *)cvt.buf;
                g_clips[id].length = cvt.len_cvt / (int)sizeof(int16_t);
                SDL_FreeWAV(wav_buf);
                return;
            }
        }
        SDL_FreeWAV(wav_buf);
    }
    synth_clip(id);
}

void audio_init(void) {
    static const char *paths[SFX_COUNT] = {
        "assets/sounds/cannon.wav",
        "assets/sounds/sword.wav",
        "assets/sounds/flintlock.wav",
        "assets/sounds/coin.wav",
        "assets/sounds/dig.wav",
        "assets/sounds/levelup.wav",
        "assets/sounds/hit.wav"
    };
    memset(g_clips, 0, sizeof(g_clips));
    memset(g_voices, 0, sizeof(g_voices));

    for (int i = 0; i < SFX_COUNT; i++) {
        try_load_wav((SfxId)i, paths[i]);
    }

    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = AUDIO_FREQ;
    want.format = AUDIO_S16LSB;
    want.channels = 1;
    want.samples = 512;
    want.callback = audio_callback;

    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_dev > 0) {
        SDL_PauseAudioDevice(g_dev, 0);
    }
}

void audio_play(SfxId id) {
    if (g_dev == 0 || id < 0 || id >= SFX_COUNT) return;
    SDL_LockAudioDevice(g_dev);
    for (int v = 0; v < MAX_VOICES; v++) {
        if (!g_voices[v].active) {
            g_voices[v].clip_id = (int)id;
            g_voices[v].pos = 0;
            g_voices[v].active = 1;
            break;
        }
    }
    SDL_UnlockAudioDevice(g_dev);
}

void audio_shutdown(void) {
    if (g_dev > 0) {
        SDL_CloseAudioDevice(g_dev);
        g_dev = 0;
    }
    for (int i = 0; i < SFX_COUNT; i++) {
        free(g_clips[i].samples);
        g_clips[i].samples = NULL;
    }
}
