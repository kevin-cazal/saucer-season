/*
 * audio.h - Procedural sound effects and music.
 *
 * Every sound is synthesized at start-up; no audio file is loaded. All
 * functions accept a NULL audio handle and then do nothing, so the game
 * keeps running on machines without a working sound device.
 */
#ifndef SS_AUDIO_H
#define SS_AUDIO_H

#include <stdbool.h>

typedef enum {
    SFX_SHOT,
    SFX_EMPTY,
    SFX_RELOAD,
    SFX_HIT,
    SFX_EXPLODE,
    SFX_BIG_EXPLODE,
    SFX_PICKUP,
    SFX_BUY,
    SFX_DENY,
    SFX_ALARM,
    SFX_WAVE_START,
    SFX_GAME_OVER,
    SFX_PUMPKIN_LOST,
    SFX_PUMPKIN_SAVED,
    SFX_COMBO,
    SFX_THUNDER,
    SFX_TOAST,
    SFX_HOVER,
    SFX_SHIELD,
    SFX_BOMB_DROP,
    SFX_CALLOUT,
    SFX_TICK,
    SFX_COUNT,
} sfx_id_t;

typedef enum {
    MUSIC_CALM,
    MUSIC_BOSS,
    MUSIC_COUNT,
} music_id_t;

typedef struct audio audio_t;

/* Returns NULL when the audio system cannot be created. */
audio_t *audio_create(void);
void audio_destroy(audio_t *audio);

/* Plays an effect; `pitch` is a playback speed factor (1 = unchanged). */
void audio_play(audio_t *audio, sfx_id_t id, float pitch);

/* Switches the looping track; does nothing if it is already playing. */
void audio_play_music(audio_t *audio, music_id_t track);

/* Master volume, 0 (silent) to 1 (full). */
void audio_set_volume(audio_t *audio, float volume);
void audio_set_music_enabled(audio_t *audio, bool enabled);
void audio_toggle_mute(audio_t *audio);
bool audio_is_muted(const audio_t *audio);

#endif /* SS_AUDIO_H */
