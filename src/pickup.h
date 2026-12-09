/*
 * pickup.h - Supply crates dropped by saucers; shoot them to collect.
 */
#ifndef SS_PICKUP_H
#define SS_PICKUP_H

#include "draw.h"
#include "weapon.h"

#include <SFML/Graphics.h>
#include <stdbool.h>

typedef struct game game_t;

typedef enum {
    PICKUP_SLOWMO, /* Slows the whole world down. */
    PICKUP_BLAST,  /* Huge blast radius. */
    PICKUP_AMMO,   /* No reload needed. */
    PICKUP_BOMB,   /* Instantly damages every saucer. */
    PICKUP_WEAPON, /* Special weapon with a single magazine. */
    PICKUP_TYPE_COUNT,
} pickup_type_t;

typedef struct {
    const char *name;
    const char *icon; /* One-letter label painted on the crate. */
    float duration;   /* Seconds; 0 for instant effects. */
    sfColor color;
} pickup_info_t;

typedef struct {
    bool active;
    pickup_type_t type;
    weapon_id_t weapon; /* For PICKUP_WEAPON crates. */
    sfVector2f position;
    float anchor_x;
    float age;
} pickup_t;

const pickup_info_t *pickup_info(pickup_type_t type);

/* Drops a random crate at `position`; ignored when the pool is full. */
void pickups_spawn(game_t *game, sfVector2f position);

void pickups_clear(game_t *game);
void pickups_update(game_t *game, float dt);
void pickups_draw(const game_t *game, draw_t *draw);

/* Collects every crate within `margin` of `point`; returns how many. */
int pickups_shoot(game_t *game, sfVector2f point, float margin);

#endif /* SS_PICKUP_H */
