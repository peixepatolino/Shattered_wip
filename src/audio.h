#ifndef AUDIO_H
#define AUDIO_H

typedef enum {
    SFX_CANNON = 0,
    SFX_SWORD,
    SFX_FLINTLOCK,
    SFX_COIN,
    SFX_DIG,
    SFX_LEVELUP,
    SFX_HIT,
    SFX_COUNT
} SfxId;

void audio_init(void);
void audio_play(SfxId id);
void audio_shutdown(void);

#endif
