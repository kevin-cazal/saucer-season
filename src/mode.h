/*
 * mode.h - Game modes and their rules.
 */
#ifndef SS_MODE_H
#define SS_MODE_H

#include <stdbool.h>

typedef enum {
    MODE_CLASSIC,    /* Waves, shop, five pumpkins. */
    MODE_RUSH,       /* Race against the clock; kills buy time. */
    MODE_LAST_STAND, /* A single pumpkin, double score. */
    MODE_VERSUS,     /* Online duel: no shop, the last patch wins. */
    MODE_COUNT,
} mode_id_t;

/* Modes played alone: they have a menu entry and saved records. */
#define MODE_SOLO_COUNT MODE_VERSUS

typedef struct {
    const char *name;
    const char *tagline;
    int pumpkins;
    bool shop;        /* Shop between waves; otherwise a free upgrade. */
    float time_limit; /* Seconds on the clock; 0 = no clock. */
    int score_scale;
} mode_info_t;

const mode_info_t *mode_info(mode_id_t mode);

#endif /* SS_MODE_H */
