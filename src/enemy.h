/*
 * enemy.h - Saucers and other flying targets: data, behavior and damage.
 */
#ifndef SS_ENEMY_H
#define SS_ENEMY_H

#include "draw.h"

#include <stdbool.h>

typedef struct game game_t;

typedef enum {
    ENEMY_SCOUT,     /* Basic saucer cruising across the sky. */
    ENEMY_DARTER,    /* Fast saucer that keeps changing altitude. */
    ENEMY_TANK,      /* Slow armored saucer. */
    ENEMY_SPLITTER,  /* Releases two minis when destroyed. */
    ENEMY_MINI,      /* Tiny, fast and erratic. */
    ENEMY_GOLD,      /* Rare jackpot that always drops a supply crate. */
    ENEMY_ABDUCTOR,  /* Steals pumpkins with a tractor beam. */
    ENEMY_CLOAKER,   /* Fades in and out of sight. */
    ENEMY_SHIELDED,  /* Energy shield absorbs a hit, then recharges. */
    ENEMY_BOMBER,    /* Drops bombs on the pumpkins it flies over. */
    ENEMY_BOMB,      /* Falling bomb: shoot it before it lands. */
    ENEMY_BALLOON,   /* Friendly mail balloon: do not shoot! */
    ENEMY_GENERATOR, /* Orbits the Warden boss and powers its shield. */
    ENEMY_DECOY,     /* Fake Phantom boss: shooting it is a mistake. */
    ENEMY_BOSS,      /* One of the bosses of boss.h, every few waves. */
    ENEMY_TYPE_COUNT,
} enemy_type_t;

/* Steps of the abductor behavior, stored in enemy_t.state. */
typedef enum {
    ABDUCT_APPROACH,
    ABDUCT_DESCEND,
    ABDUCT_BEAM,
    ABDUCT_ASCEND,
} abduct_state_t;

typedef struct {
    float radius;
    float aspect; /* Hit box height divided by its width. */
    float speed;
    float bob_height; /* Vertical swing while cruising. */
    float bob_rate;
    int hp;
    int score;
    int scrap;
    sfColor hull;
    sfColor dome;
} enemy_info_t;

typedef struct {
    bool active;
    enemy_type_t type;
    sfVector2f position;
    sfVector2f velocity;
    float anchor; /* Rest altitude (or rest abscissa for balloons). */
    float phase;
    float age;
    float timer;
    float hit_flash; /* 1 right after a hit, fades to 0. */
    float frozen;    /* Seconds left frozen solid by the Cryo Cannon. */
    int state;
    int step;    /* Sub-state used by the bosses. */
    int variant; /* Boss kind (boss_kind_t). */
    float aux;   /* Second timer used by the bosses. */
    int counter;
    int hp;
    int max_hp;
    int pumpkin; /* Claimed pumpkin index, or FIELD_NO_PUMPKIN. */
} enemy_t;

const enemy_info_t *enemy_info(enemy_type_t type);

/* Spawns an enemy at its natural entry point; NULL when the pool is full. */
enemy_t *enemy_spawn(game_t *game, enemy_type_t type);

/* Releases two minis / a falling bomb at `position`. */
void enemy_spawn_minis(game_t *game, sfVector2f position);
void enemy_drop_bomb(game_t *game, sfVector2f position);

void enemies_clear(game_t *game);
void enemies_update(game_t *game, float dt);

/* Cosmetic part of the update only (exhaust trails), for online guests. */
void enemies_animate(game_t *game, float dt);
void enemies_draw(const game_t *game, draw_t *draw);

/* Number of active enemies, friendly balloons included. */
int enemies_count(const game_t *game);

/* The active boss, or NULL. */
const enemy_t *enemies_find_boss(const game_t *game);

/* How visible the enemy is, 0..1 (cloakers fade in and out). */
float enemy_opacity(const enemy_t *enemy);

/* True while shots bounce off: energy shield up, boss protected. */
bool enemy_is_shielded(const enemy_t *enemy);

/* True for a hostile enemy that is on screen and can be hit right now. */
bool enemy_is_threat(const enemy_t *enemy);

bool enemy_contains(const enemy_t *enemy, sfVector2f point, float margin);
void enemy_damage(game_t *game, enemy_t *enemy, int amount);

/*
 * Damages every enemy within `margin` of `point` and returns the number of
 * hostile targets that were hit.
 */
int enemies_shoot(game_t *game, sfVector2f point, float margin, int damage);

/* Damages every hostile enemy on screen (EMP bomb). */
void enemies_damage_all(game_t *game, int damage);

/* Damages everything within `width` of a segment; returns hostile hits. */
int enemies_shoot_line(game_t *game, sfVector2f from, sfVector2f to,
                       float width, int damage);

/* Freezes the hostiles within `radius` of `point`; returns how many. */
int enemies_freeze(game_t *game, sfVector2f point, float radius, float seconds);

#endif /* SS_ENEMY_H */
