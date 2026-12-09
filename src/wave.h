/*
 * wave.h - Wave director: decides what spawns and when.
 */
#ifndef SS_WAVE_H
#define SS_WAVE_H

#include <stdbool.h>

typedef struct game game_t;

#define WAVE_BOSS_PERIOD 5

typedef struct {
    int number;
    int to_spawn;      /* Enemies still waiting to enter. */
    float spawn_timer; /* Seconds before the next spawn. */
    float intro_timer; /* Seconds left on the "WAVE N" banner. */
    float speed_scale; /* Enemy speed multiplier of this wave. */
    bool boss;
    int bonus_score;   /* End-of-wave bonus, for the summary banner. */
    bool sharpshooter; /* Accuracy bonus earned this wave. */
} wave_t;

void wave_begin(game_t *game, int number);
void wave_update(game_t *game, float dt);
bool wave_is_cleared(const game_t *game);

/* Stops any further spawn (called when the boss dies). */
void wave_stop_spawning(game_t *game);

/* Computes and grants the end-of-wave bonus. */
void wave_award_bonus(game_t *game);

/* Gameplay hint displayed under the wave banner. */
const char *wave_tip(int number);

#endif /* SS_WAVE_H */
