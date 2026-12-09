/*
 * audio.c - Procedural sound effects and music.
 */
#include "audio.h"

#include "config.h"
#include "util.h"

#include <SFML/Audio.h>
#include <math.h>
#include <stdlib.h>

#define AUDIO_RATE     22050
#define AUDIO_VOICES   16
#define SAMPLE_PEAK    32767.0f
#define ATTACK_TIME    0.004f
#define RELEASE_TIME   0.012f
#define MASTER_VOLUME  100.0f
#define NO_TRACK       (-1)
#define MUSIC_VOLUME   38.0f
#define MUSIC_BPM      112
#define MUSIC_BARS     8
#define STEPS_PER_BAR  16
#define MUSIC_STEPS    (MUSIC_BARS * STEPS_PER_BAR)
#define STEP_SAMPLES   (AUDIO_RATE * 60 / MUSIC_BPM / 4)
#define MUSIC_SAMPLES  (MUSIC_STEPS * STEP_SAMPLES)
#define MUSIC_GAIN     0.6f
#define BASS_ROOT_HZ   55.0f
#define ARP_ROOT_HZ    220.0f
#define CHORD_SIZE     3
#define CHORD_COUNT    4
#define BARS_PER_CHORD 2

typedef enum {
    WAVE_SINE,
    WAVE_SQUARE,
    WAVE_SAW,
} waveform_t;

/* Recipe of one synthesized note or sound effect. */
typedef struct {
    waveform_t wave;
    float duration;   /* Seconds. */
    float freq_start; /* Hz, swept exponentially toward freq_end. */
    float freq_end;
    float noise_mix; /* 0 = pure tone, 1 = pure noise. */
    float decay;     /* Exponential volume decay rate. */
    float lowpass;   /* Noise filter: 1 = bright, near 0 = muffled. */
    float volume;
    int arp_steps;   /* Number of pitch steps (1 = no arpeggio). */
    float arp_ratio; /* Frequency ratio applied at each step. */
} voice_t;

/* Arrangement of one music loop. */
typedef struct {
    const int (*chords)[CHORD_SIZE];
    const bool *bass_pattern;
    int kick_period; /* Steps between two kicks. */
    int hat_period;  /* Steps between two hi-hats. */
    int arp_shift;   /* Semitones added to the arpeggio. */
} track_t;

struct audio {
    sfSoundBuffer *buffers[SFX_COUNT];
    sfSound *voices[AUDIO_VOICES];
    sfSoundBuffer *music_buffers[MUSIC_COUNT];
    sfSound *music;
    size_t next_voice;
    int track; /* Playing music_id_t, or NO_TRACK. */
    float volume;
    bool music_enabled;
    bool muted;
};

static const voice_t SFX_VOICES[SFX_COUNT] = {
    [SFX_SHOT] = {WAVE_SQUARE, 0.24f, 240, 55, 0.80f, 13, 0.55f, 0.90f, 1, 1},
    [SFX_EMPTY] = {WAVE_SQUARE, 0.05f, 900, 700, 0.30f, 40, 1.00f, 0.40f, 1, 1},
    [SFX_RELOAD] = {WAVE_SAW, 0.18f, 300, 300, 0.25f, 9, 0.80f, 0.40f, 2, 1.5f},
    [SFX_HIT] = {WAVE_SQUARE, 0.08f, 700, 400, 0.30f, 25, 1.00f, 0.45f, 1, 1},
    [SFX_EXPLODE] = {WAVE_SINE, 0.45f, 160, 40, 0.85f, 7, 0.25f, 0.95f, 1, 1},
    [SFX_BIG_EXPLODE] = {WAVE_SINE, 1.30f, 110, 25, 0.90f, 3, 0.15f, 1, 1, 1},
    [SFX_PICKUP] = {WAVE_SQUARE, 0.32f, 660, 660, 0, 4, 1, 0.40f, 4, 1.26f},
    [SFX_BUY] = {WAVE_SINE, 0.26f, 520, 520, 0, 6, 1, 0.50f, 3, 1.5f},
    [SFX_DENY] = {WAVE_SAW, 0.22f, 160, 110, 0, 8, 1, 0.45f, 1, 1},
    [SFX_ALARM] = {WAVE_SQUARE, 0.50f, 880, 880, 0, 2, 1, 0.30f, 4, 0.8f},
    [SFX_WAVE_START] = {WAVE_SINE, 0.60f, 330, 330, 0, 3, 1, 0.50f, 4, 1.335f},
    [SFX_GAME_OVER] = {WAVE_SAW, 1.20f, 330, 330, 0, 2, 1, 0.45f, 6, 0.84f},
    [SFX_PUMPKIN_LOST] = {WAVE_SINE, 0.50f, 300, 80, 0, 5, 1, 0.60f, 1, 1},
    [SFX_PUMPKIN_SAVED] = {WAVE_SINE, 0.30f, 400, 400, 0, 5, 1, 0.5f, 3, 1.25f},
    [SFX_COMBO] = {WAVE_SINE, 0.15f, 880, 1320, 0, 12, 1, 0.35f, 1, 1},
    [SFX_THUNDER] = {WAVE_SAW, 0.90f, 90, 30, 0.90f, 4, 0.60f, 1, 1, 1},
    [SFX_TOAST] = {WAVE_SQUARE, 0.50f, 523, 523, 0, 3, 1, 0.32f, 5, 1.189f},
    [SFX_HOVER] = {WAVE_SINE, 0.04f, 1200, 1400, 0, 30, 1, 0.20f, 1, 1},
    [SFX_SHIELD] = {WAVE_SINE, 0.25f, 1800, 900, 0.10f, 10, 1, 0.40f, 1, 1},
    [SFX_BOMB_DROP] = {WAVE_SINE, 0.90f, 1500, 400, 0, 1, 1, 0.28f, 1, 1},
    [SFX_CALLOUT] = {WAVE_SAW, 0.35f, 220, 660, 0.10f, 5, 1, 0.38f, 1, 1},
    [SFX_TICK] = {WAVE_SQUARE, 0.05f, 1000, 1000, 0, 30, 1, 0.30f, 1, 1},
};

/* Semitone offsets from A: Am, F, C, G. */
static const int CALM_CHORDS[CHORD_COUNT][CHORD_SIZE] = {
    {0, 3, 7},
    {-4, 0, 3},
    {3, 7, 10},
    {-2, 2, 5},
};

/* Am, G, F, E: a tenser descending line for boss fights. */
static const int BOSS_CHORDS[CHORD_COUNT][CHORD_SIZE] = {
    {0, 3, 7},
    {-2, 2, 5},
    {-4, 0, 3},
    {-5, -1, 2},
};

static const int ARP_PATTERN[STEPS_PER_BAR] = {0, 1, 2, 1, 2, 1, 0, 2,
                                               0, 2, 1, 2, 0, 1, 2, 1};
static const bool CALM_BASS[STEPS_PER_BAR] = {1, 0, 0, 1, 0, 0, 1, 0,
                                              1, 0, 0, 1, 0, 1, 0, 0};
static const bool BOSS_BASS[STEPS_PER_BAR] = {1, 0, 1, 0, 1, 0, 1, 1,
                                              1, 0, 1, 0, 1, 0, 1, 1};

static const track_t TRACKS[MUSIC_COUNT] = {
    [MUSIC_CALM] = {CALM_CHORDS, CALM_BASS, 4, 2, 0},
    [MUSIC_BOSS] = {BOSS_CHORDS, BOSS_BASS, 2, 1, 12},
};

static float oscillator(waveform_t wave, float phase)
{
    switch (wave) {
    case WAVE_SQUARE:
        return (phase < 0.5f) ? 1.0f : -1.0f;
    case WAVE_SAW:
        return 2.0f * phase - 1.0f;
    case WAVE_SINE:
    default:
        return sinf(phase * TAU_F);
    }
}

static float envelope(const voice_t *voice, float time)
{
    float attack = math_clamp(time / ATTACK_TIME, 0.0f, 1.0f);
    float release =
        math_clamp((voice->duration - time) / RELEASE_TIME, 0.0f, 1.0f);

    return expf(-voice->decay * time) * attack * release * voice->volume;
}

static float frequency_at(const voice_t *voice, float progress)
{
    float sweep = powf(voice->freq_end / voice->freq_start, progress);
    float step = floorf(progress * (float)voice->arp_steps);

    return voice->freq_start * sweep * powf(voice->arp_ratio, step);
}

/*
 * Adds one voice to `mix`, starting at sample `offset`. Samples that go past
 * the end wrap around to the beginning, which keeps looped music seamless.
 */
static void synth_mix(float *mix, size_t total, size_t offset,
                      const voice_t *voice)
{
    size_t count = (size_t)(voice->duration * (float)AUDIO_RATE);
    rng_t noise_rng;
    float phase = 0.0f;
    float filtered = 0.0f;

    rng_seed(&noise_rng, (uint32_t)(offset + 1));
    for (size_t i = 0; i < count; i++) {
        float time = (float)i / (float)AUDIO_RATE;
        float progress = (float)i / (float)count;
        float noise = rng_range(&noise_rng, -1.0f, 1.0f);
        float tone = oscillator(voice->wave, phase);

        filtered += voice->lowpass * (noise - filtered);
        phase += frequency_at(voice, progress) / (float)AUDIO_RATE;
        phase -= floorf(phase);
        mix[(offset + i) % total] +=
            math_lerp(tone, filtered, voice->noise_mix) * envelope(voice, time);
    }
}

/* Converts a float mix to a sound buffer; returns NULL on failure. */
static sfSoundBuffer *buffer_from_mix(const float *mix, size_t count)
{
    sfInt16 *samples = malloc(count * sizeof(*samples));
    sfSoundBuffer *buffer = NULL;

    if (samples == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < count; i++) {
        samples[i] = (sfInt16)(tanhf(mix[i]) * SAMPLE_PEAK);
    }
    buffer = sfSoundBuffer_createFromSamples(samples, count, 1, AUDIO_RATE);
    free(samples);
    return buffer;
}

static sfSoundBuffer *render_sfx(const voice_t *voice)
{
    size_t count = (size_t)(voice->duration * (float)AUDIO_RATE);
    float *mix = calloc(count, sizeof(*mix));
    sfSoundBuffer *buffer = NULL;

    if (mix == NULL) {
        return NULL;
    }
    synth_mix(mix, count, 0, voice);
    buffer = buffer_from_mix(mix, count);
    free(mix);
    return buffer;
}

static float semitones(float root, int offset)
{
    return root * powf(2.0f, (float)offset / 12.0f);
}

static void mix_drums(float *mix, const track_t *track, int step, size_t offset)
{
    static const voice_t kick = {WAVE_SINE, 0.16f, 130,  40, 0,
                                 18,        1,     0.9f, 1,  1};
    static const voice_t snare = {WAVE_SINE, 0.12f, 220,   160, 0.85f,
                                  22,        0.9f,  0.45f, 1,   1};
    static const voice_t hat = {WAVE_SINE, 0.04f, 8000,  8000, 1,
                                60,        1,     0.14f, 1,    1};

    if (step % track->kick_period == 0) {
        synth_mix(mix, MUSIC_SAMPLES, offset, &kick);
    }
    if (step % 8 == 4) {
        synth_mix(mix, MUSIC_SAMPLES, offset, &snare);
    }
    if (step % track->hat_period == track->hat_period - 1) {
        synth_mix(mix, MUSIC_SAMPLES, offset, &hat);
    }
}

static void mix_harmony(float *mix, const track_t *track, int step,
                        size_t offset)
{
    int bar = step / STEPS_PER_BAR;
    int beat = step % STEPS_PER_BAR;
    const int *chord = track->chords[(bar / BARS_PER_CHORD) % CHORD_COUNT];
    int octave = (bar % 2 == 1 && beat >= STEPS_PER_BAR / 2) ? 12 : 0;
    int note = chord[ARP_PATTERN[beat]] + octave + track->arp_shift;
    voice_t bass = {WAVE_SAW, 0.26f, 0, 0, 0, 7, 1, 0.34f, 1, 1};
    voice_t arp = {WAVE_SQUARE, 0.12f, 0, 0, 0, 14, 1, 0.11f, 1, 1};

    if (track->bass_pattern[beat]) {
        bass.freq_start = semitones(BASS_ROOT_HZ, chord[0]);
        bass.freq_end = bass.freq_start;
        synth_mix(mix, MUSIC_SAMPLES, offset, &bass);
    }
    arp.freq_start = semitones(ARP_ROOT_HZ, note);
    arp.freq_end = arp.freq_start;
    synth_mix(mix, MUSIC_SAMPLES, offset, &arp);
}

static sfSoundBuffer *render_music(const track_t *track)
{
    float *mix = calloc(MUSIC_SAMPLES, sizeof(*mix));
    sfSoundBuffer *buffer = NULL;

    if (mix == NULL) {
        return NULL;
    }
    for (int step = 0; step < MUSIC_STEPS; step++) {
        size_t offset = (size_t)step * STEP_SAMPLES;

        mix_drums(mix, track, step, offset);
        mix_harmony(mix, track, step, offset);
    }
    for (size_t i = 0; i < MUSIC_SAMPLES; i++) {
        mix[i] *= MUSIC_GAIN;
    }
    buffer = buffer_from_mix(mix, MUSIC_SAMPLES);
    free(mix);
    return buffer;
}

static void apply_volume(const audio_t *audio)
{
    float volume = audio->muted ? 0.0f : audio->volume * MASTER_VOLUME;

    sfListener_setGlobalVolume(volume);
    if (audio->music != NULL) {
        sfSound_setVolume(audio->music,
                          audio->music_enabled ? MUSIC_VOLUME : 0.0f);
    }
}

audio_t *audio_create(void)
{
    audio_t *audio = calloc(1, sizeof(*audio));

    if (audio == NULL) {
        return NULL;
    }
    for (int i = 0; i < SFX_COUNT; i++) {
        audio->buffers[i] = render_sfx(&SFX_VOICES[i]);
    }
    for (int i = 0; i < AUDIO_VOICES; i++) {
        audio->voices[i] = sfSound_create();
    }
    for (int i = 0; i < MUSIC_COUNT; i++) {
        audio->music_buffers[i] = render_music(&TRACKS[i]);
    }
    audio->music = sfSound_create();
    audio->track = NO_TRACK;
    audio->volume = 1.0f;
    audio->music_enabled = true;
    apply_volume(audio);
    return audio;
}

void audio_destroy(audio_t *audio)
{
    if (audio == NULL) {
        return;
    }
    /* Sounds must be released before the buffers they are playing. */
    if (audio->music != NULL) {
        sfSound_destroy(audio->music);
    }
    for (int i = 0; i < AUDIO_VOICES; i++) {
        if (audio->voices[i] != NULL) {
            sfSound_destroy(audio->voices[i]);
        }
    }
    for (int i = 0; i < MUSIC_COUNT; i++) {
        if (audio->music_buffers[i] != NULL) {
            sfSoundBuffer_destroy(audio->music_buffers[i]);
        }
    }
    for (int i = 0; i < SFX_COUNT; i++) {
        if (audio->buffers[i] != NULL) {
            sfSoundBuffer_destroy(audio->buffers[i]);
        }
    }
    free(audio);
}

void audio_play(audio_t *audio, sfx_id_t id, float pitch)
{
    sfSound *voice = NULL;

    if (audio == NULL || audio->buffers[id] == NULL) {
        return;
    }
    voice = audio->voices[audio->next_voice];
    audio->next_voice = (audio->next_voice + 1) % AUDIO_VOICES;
    if (voice == NULL) {
        return;
    }
    sfSound_stop(voice);
    sfSound_setBuffer(voice, audio->buffers[id]);
    sfSound_setPitch(voice, pitch);
    sfSound_play(voice);
}

void audio_play_music(audio_t *audio, music_id_t track)
{
    if (audio == NULL || audio->music == NULL || audio->track == (int)track ||
        audio->music_buffers[track] == NULL) {
        return;
    }
    audio->track = (int)track;
    sfSound_stop(audio->music);
    sfSound_setBuffer(audio->music, audio->music_buffers[track]);
    sfSound_setLoop(audio->music, sfTrue);
    apply_volume(audio);
    sfSound_play(audio->music);
}

void audio_set_volume(audio_t *audio, float volume)
{
    if (audio == NULL) {
        return;
    }
    audio->volume = math_clamp(volume, 0.0f, 1.0f);
    apply_volume(audio);
}

void audio_set_music_enabled(audio_t *audio, bool enabled)
{
    if (audio == NULL) {
        return;
    }
    audio->music_enabled = enabled;
    apply_volume(audio);
}

void audio_toggle_mute(audio_t *audio)
{
    if (audio == NULL) {
        return;
    }
    audio->muted = !audio->muted;
    apply_volume(audio);
}

bool audio_is_muted(const audio_t *audio)
{
    return audio != NULL && audio->muted;
}
