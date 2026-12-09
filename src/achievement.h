/*
 * achievement.h - Persistent achievements and their on-screen toasts.
 */
#ifndef SS_ACHIEVEMENT_H
#define SS_ACHIEVEMENT_H

#include "draw.h"
#include "save.h"

typedef struct game game_t;

#define MAX_TOASTS 3

typedef enum {
    ACH_FIRST_BLOOD,
    ACH_COMBO_MASTER,
    ACH_ON_FIRE,
    ACH_MULTI_KILL,
    ACH_GOLD_RUSH,
    ACH_GUARDIAN,
    ACH_SHARPSHOOTER,
    ACH_STORM_CALLER,
    ACH_BOSS_SLAYER,
    ACH_GLOBETROTTER,
    ACH_SPEED_DEMON,
    ACH_LONE_HERO,
    ACH_TYCOON,
    ACH_VETERAN,
    ACH_COUNT,
} achievement_id_t;

typedef struct {
    const char *name;
    const char *description;
} achievement_info_t;

/* Notification shown for a few seconds after an unlock. */
typedef struct {
    achievement_id_t id;
    float life; /* Seconds left; the slot is free when <= 0. */
} toast_t;

const achievement_info_t *achievement_info(achievement_id_t id);
bool achievement_is_unlocked(const save_t *save, achievement_id_t id);
int achievement_count_unlocked(const save_t *save);

/* Unlocks once, saves, and shows a toast; later calls do nothing. */
void achievement_unlock(game_t *game, achievement_id_t id);

void achievements_update(game_t *game, float dt);
void achievements_draw_toasts(const game_t *game, draw_t *draw);

#endif /* SS_ACHIEVEMENT_H */
