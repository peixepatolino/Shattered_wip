#ifndef AUDIO_H
#define AUDIO_H

#include "types.h"

typedef enum {
    SFX_CANNON = 0,
    SFX_SWORD,
    SFX_GUN,
    SFX_COIN,
    SFX_DIG,
    SFX_TALK,
    SFX_HIT
} SfxType;

void audio_init(void);
void audio_set_region(RegionId reg);
void audio_play_sfx(SfxType sfx);
void audio_shutdown(void);

#endif
