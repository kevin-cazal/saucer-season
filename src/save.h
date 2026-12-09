/*
 * save.h - Persistent records, achievements, lifetime stats and settings.
 */
#ifndef SS_SAVE_H
#define SS_SAVE_H

#include "mode.h"
#include "pad.h"

#include "scores.h"

#include <stdbool.h>

#define SETTINGS_MAX_VOLUME 10

typedef struct {
    int volume; /* 0..SETTINGS_MAX_VOLUME. */
    bool music;
    bool shake;
    bool fullscreen;
    pad_binds_t pad; /* Controller buttons and stick speed. */
} settings_t;

typedef struct {
    int high_scores[MODE_SOLO_COUNT];
    int best_waves[MODE_SOLO_COUNT];
    unsigned achievements; /* One bit per achievement_id_t. */
    int total_kills;
    int total_runs;
    int total_saved; /* Pumpkins rescued from a tractor beam. */
    int total_bosses;
    settings_t settings;
    char name[SCORES_NAME_LENGTH]; /* Shown on the leaderboard. */
} save_t;

/* Fills `save` from disk, or with defaults when no valid file exists. */
void save_load(save_t *save);

/* Returns false when the file could not be written. */
bool save_store(const save_t *save);

#endif /* SS_SAVE_H */
