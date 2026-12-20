#include "audio.h"
#include <pspkernel.h>
#include <pspaudio.h>
#include <math.h>
#include <string.h>

#define AUDIO_SAMPLES 512
#define SAMPLE_RATE 44100.0f

static volatile int g_audio_running = 0;
static volatile int g_current_region = 0;
static volatile int g_sfx_active = 0;
static volatile int g_sfx_type = 0;
static volatile float g_sfx_time = 0.0f;
static int g_audio_ch = -1;
static int g_audio_thid = -1;

/* 4-Bar (64-step) varied melodies per biome so loops feel rich and musical */
static const float OST_MELODY[4][64] = {
    /* NW: Emerald Shallows — Tropical Adventure (A-B-A-C) */
    { 329.6f, 392.0f, 440.0f, 523.3f, 493.9f, 440.0f, 392.0f, 0.0f,
      293.7f, 329.6f, 392.0f, 440.0f, 392.0f, 329.6f, 293.7f, 0.0f,
      392.0f, 440.0f, 493.9f, 587.3f, 523.3f, 493.9f, 440.0f, 392.0f,
      329.6f, 392.0f, 523.3f, 493.9f, 440.0f, 0.0f,   392.0f, 0.0f,
      329.6f, 392.0f, 440.0f, 523.3f, 493.9f, 440.0f, 392.0f, 329.6f,
      293.7f, 329.6f, 392.0f, 440.0f, 392.0f, 329.6f, 261.6f, 0.0f,
      523.3f, 493.9f, 440.0f, 392.0f, 440.0f, 493.9f, 523.3f, 587.3f,
      523.3f, 392.0f, 329.6f, 293.7f, 261.6f, 0.0f,   0.0f,   0.0f },

    /* NE: Sovereign Strait — Regal Naval Brass March (A-B-A-C) */
    { 261.6f, 0.0f,   329.6f, 392.0f, 392.0f, 440.0f, 392.0f, 329.6f,
      293.7f, 329.6f, 392.0f, 523.3f, 493.9f, 440.0f, 392.0f, 0.0f,
      440.0f, 493.9f, 523.3f, 523.3f, 587.3f, 523.3f, 493.9f, 440.0f,
      392.0f, 329.6f, 293.7f, 329.6f, 392.0f, 0.0f,   0.0f,   0.0f,
      261.6f, 329.6f, 392.0f, 523.3f, 493.9f, 440.0f, 392.0f, 329.6f,
      349.2f, 392.0f, 440.0f, 392.0f, 329.6f, 293.7f, 261.6f, 0.0f,
      392.0f, 440.0f, 493.9f, 523.3f, 587.3f, 523.3f, 493.9f, 392.0f,
      523.3f, 0.0f,   392.0f, 0.0f,   523.3f, 0.0f,   0.0f,   0.0f },

    /* SW: Shattered Shoals — Mysterious Minor Pirate Shanty (A-B-A-C) */
    { 220.0f, 261.6f, 293.7f, 329.6f, 293.7f, 261.6f, 246.9f, 220.0f,
      196.0f, 220.0f, 261.6f, 293.7f, 261.6f, 220.0f, 196.0f, 0.0f,
      329.6f, 349.2f, 392.0f, 349.2f, 329.6f, 293.7f, 261.6f, 293.7f,
      329.6f, 293.7f, 261.6f, 246.9f, 220.0f, 0.0f,   164.8f, 0.0f,
      220.0f, 261.6f, 329.6f, 392.0f, 349.2f, 329.6f, 293.7f, 261.6f,
      246.9f, 261.6f, 293.7f, 246.9f, 220.0f, 196.0f, 164.8f, 0.0f,
      293.7f, 329.6f, 349.2f, 392.0f, 440.0f, 392.0f, 349.2f, 329.6f,
      293.7f, 261.6f, 246.9f, 196.0f, 220.0f, 0.0f,   0.0f,   0.0f },

    /* SE: The Ashen Maw — Dramatic Volcanic Frontier (A-B-A-C) */
    { 146.8f, 155.6f, 146.8f, 220.0f, 207.7f, 196.0f, 174.6f, 146.8f,
      146.8f, 174.6f, 196.0f, 220.0f, 233.1f, 220.0f, 174.6f, 0.0f,
      293.7f, 277.2f, 261.6f, 233.1f, 220.0f, 196.0f, 174.6f, 155.6f,
      146.8f, 155.6f, 174.6f, 196.0f, 220.0f, 0.0f,   146.8f, 0.0f,
      146.8f, 220.0f, 233.1f, 220.0f, 196.0f, 174.6f, 155.6f, 146.8f,
      130.8f, 146.8f, 174.6f, 196.0f, 174.6f, 155.6f, 130.8f, 0.0f,
      220.0f, 233.1f, 261.6f, 293.7f, 261.6f, 233.1f, 220.0f, 196.0f,
      174.6f, 155.6f, 146.8f, 130.8f, 146.8f, 0.0f,   0.0f,   0.0f }
};

static const float OST_BASS[4][16] = {
    { 130.8f, 196.0f, 146.8f, 196.0f, 130.8f, 164.8f, 146.8f, 196.0f,
      174.6f, 196.0f, 164.8f, 130.8f, 146.8f, 196.0f, 130.8f, 130.8f },
    { 130.8f, 130.8f, 164.8f, 196.0f, 174.6f, 196.0f, 130.8f, 196.0f,
      146.8f, 196.0f, 164.8f, 196.0f, 174.6f, 146.8f, 196.0f, 130.8f },
    { 110.0f, 110.0f, 130.8f, 146.8f, 110.0f,  98.0f, 110.0f,  82.4f,
      130.8f, 146.8f, 164.8f, 146.8f, 130.8f, 110.0f,  98.0f, 110.0f },
    {  73.4f,  73.4f,  87.3f,  73.4f,  77.8f,  73.4f,  65.4f,  73.4f,
       87.3f,  98.0f, 110.0f,  98.0f,  87.3f,  77.8f,  65.4f,  73.4f }
};

static int audio_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    static int16_t buf[AUDIO_SAMPLES * 2];
    float phase_m = 0.0f;
    float phase_b = 0.0f;
    float step_timer = 0.0f;
    int step = 0;
    uint32_t rng = 1234567u;

    while (g_audio_running) {
        int reg = g_current_region;
        if (reg < 0 || reg > 3) reg = 0;
        float tempo = (reg == 3) ? 0.22f : ((reg == 1) ? 0.29f : 0.26f);

        for (int i = 0; i < AUDIO_SAMPLES; i++) {
            float dt = 1.0f / SAMPLE_RATE;
            step_timer += dt;
            if (step_timer >= tempo) {
                step_timer -= tempo;
                step = (step + 1) & 63;
            }

            float note_env = 1.0f - (step_timer / tempo);
            float fm = OST_MELODY[reg][step];
            float fb = OST_BASS[reg][(step >> 2) & 15];

            /* Softer, pleasant OST volume (~45% lower than v4) */
            float mix = 0.0f;
            if (fm > 1.0f) {
                phase_m += fm * dt;
                if (phase_m >= 1.0f) phase_m -= 1.0f;
                float tri = (phase_m < 0.5f) ? (4.0f * phase_m - 1.0f) : (3.0f - 4.0f * phase_m);
                mix += tri * 0.075f * note_env;
            }
            if (fb > 1.0f) {
                phase_b += fb * dt;
                if (phase_b >= 1.0f) phase_b -= 1.0f;
                float tri_b = (phase_b < 0.5f) ? (4.0f * phase_b - 1.0f) : (3.0f - 4.0f * phase_b);
                mix += tri_b * 0.045f * (0.4f + 0.6f * note_env);
            }

            /* Crisp SFX Layer */
            if (g_sfx_active) {
                float st = g_sfx_time;
                g_sfx_time += dt;
                rng = rng * 1664525u + 1013904223u;
                float noise = ((float)((rng >> 16) & 0xFFFF) / 32768.0f) - 1.0f;
                float dur = (g_sfx_type == SFX_CANNON) ? 0.28f : 0.15f;
                if (st >= dur) {
                    g_sfx_active = 0;
                } else {
                    float env = 1.0f - (st / dur);
                    float s = 0.0f;
                    if (g_sfx_type == SFX_CANNON) s = (noise * 0.7f + sinf(6.28f * (110.0f - st * 180.0f) * st) * 0.5f) * env;
                    else if (g_sfx_type == SFX_SWORD) s = (noise * 0.35f + sinf(6.28f * (700.0f + st * 1400.0f) * st) * 0.45f) * env;
                    else if (g_sfx_type == SFX_GUN) s = noise * env * env * 0.85f;
                    else if (g_sfx_type == SFX_COIN) s = sinf(6.28f * ((st < 0.07f) ? 987.0f : 1318.0f) * st) * env * 0.5f;
                    else if (g_sfx_type == SFX_TALK) s = sinf(6.28f * (380.0f + st * 400.0f) * st) * env * 0.35f;
                    else s = (noise * 0.5f + sinf(6.28f * 180.0f * st) * 0.4f) * env;
                    mix += s * 0.36f;
                }
            }

            if (mix > 0.95f) mix = 0.95f;
            if (mix < -0.95f) mix = -0.95f;
            int16_t samp = (int16_t)(mix * 28000.0f);
            buf[i * 2]     = samp;
            buf[i * 2 + 1] = samp;
        }
        sceAudioOutputBlocking(g_audio_ch, PSP_AUDIO_VOLUME_MAX, buf);
    }
    return 0;
}

void audio_init(void) {
    g_audio_ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, AUDIO_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
    if (g_audio_ch < 0) return;
    g_audio_running = 1;
    g_audio_thid = sceKernelCreateThread("ost_thread", audio_thread, 0x12, 0x4000, 0, NULL);
    if (g_audio_thid >= 0) {
        sceKernelStartThread(g_audio_thid, 0, NULL);
    }
}

void audio_set_region(RegionId reg) {
    g_current_region = (int)reg;
}

void audio_play_sfx(SfxType sfx) {
    g_sfx_type = (int)sfx;
    g_sfx_time = 0.0f;
    g_sfx_active = 1;
}

void audio_shutdown(void) {
    g_audio_running = 0;
    if (g_audio_ch >= 0) {
        sceAudioChRelease(g_audio_ch);
        g_audio_ch = -1;
    }
}
