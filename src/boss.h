/*
 * boss.h - Boss saucers: four kinds, each with its own fight mechanic.
 *
 * A boss is a regular enemy_t of type ENEMY_BOSS; this module drives it and
 * its helpers (shield generators, decoys).
 */
#ifndef SS_BOSS_H
#define SS_BOSS_H

#include "enemy.h"

typedef enum {
    BOSS_MOTHERSHIP, /* Carrier: launches minis, abductors and bombs. */
    BOSS_WARDEN,     /* Invulnerable until its generators are destroyed. */
    BOSS_PHANTOM,    /* Teleports and hides among decoys. */
    BOSS_HARVESTER,  /* Armored; only its core is weak, while it beams. */
    BOSS_KIND_COUNT,
} boss_kind_t;

/* Stage of any boss fight, stored in enemy_t.state. */
typedef enum {
    BOSS_ENTER,
    BOSS_FIGHT,
    BOSS_RAGE, /* Below half health: everything happens faster. */
} boss_state_t;

/* Kind-specific steps, stored in enemy_t.step. */
typedef enum {
    WARDEN_CHARGING, /* About to deploy a new set of generators. */
    WARDEN_SHIELDED,
    WARDEN_EXPOSED,
} warden_step_t;

typedef enum {
    PHANTOM_SHOWN,
    PHANTOM_FADING,
    PHANTOM_GONE,
    PHANTOM_APPEARING,
} phantom_step_t;

typedef enum {
    HARVESTER_CRUISE, /* Armor closed, looking for a pumpkin. */
    HARVESTER_BEAM,   /* Core open, lifting a pumpkin. */
    HARVESTER_STUNNED,
} harvester_step_t;

typedef struct {
    const char *name;
    const char *tip; /* Shown while the boss wave starts. */
    int hp_percent;  /* Health relative to the Mothership's. */
    sfColor hull;
    sfColor dome;
} boss_info_t;

const boss_info_t *boss_info(boss_kind_t kind);

/* The boss met on wave `number` (the kinds take turns). */
boss_kind_t boss_kind_for_wave(int number);

/* Sets up a freshly spawned boss for the current wave. */
void boss_place(const game_t *game, enemy_t *boss);
void boss_update(game_t *game, enemy_t *boss, float dt);
void boss_update_generator(const game_t *game, enemy_t *generator);
void boss_update_decoy(const game_t *game, enemy_t *decoy);

/* True while shots bounce off the boss (shield up, armor closed). */
bool boss_deflects(const enemy_t *boss);

/* True while the boss cannot even be aimed at (Phantom out of sight). */
bool boss_is_hidden(const enemy_t *boss);

/* Visibility of a boss or of a decoy, 0..1. */
float boss_opacity(const game_t *game, const enemy_t *enemy);

/* Lets the boss react to `amount` points of damage it just took. */
void boss_note_damage(enemy_t *boss, int amount);

/* Final explosion; also removes the generators and decoys left behind. */
void boss_destroy(game_t *game, const enemy_t *boss);

/* A decoy was shot: it bursts into a pair of angry minis. */
void boss_pop_decoy(game_t *game, const enemy_t *decoy);

/* One-line advice on how to hurt the boss right now ("" for none). */
const char *boss_hint(const enemy_t *boss);

/* Draws a boss, a generator or a decoy. */
void boss_draw(const game_t *game, draw_t *draw, const enemy_t *enemy);

#endif /* SS_BOSS_H */
