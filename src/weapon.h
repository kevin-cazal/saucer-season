/*
 * weapon.h - Special weapons found in supply crates.
 *
 * The blaster is the player's permanent gun (see player.h). A special weapon
 * comes with a single magazine; grabbing a crate of the weapon already held,
 * or an Endless Ammo crate, adds a spare one. It is thrown away once empty.
 */
#ifndef SS_WEAPON_H
#define SS_WEAPON_H

#include "draw.h"

#include <stdbool.h>

#define MAX_ROCKETS 4

typedef struct game game_t;

typedef enum {
    WEAPON_NONE,    /* Only the blaster. */
    WEAPON_SCATTER, /* Cloud of pellets around the crosshair. */
    WEAPON_RAIL,    /* Beam piercing every saucer on its line. */
    WEAPON_ROCKET,  /* Slow rocket that explodes where it was aimed. */
    WEAPON_MINIGUN, /* Fires for as long as the trigger is held. */
    WEAPON_CRYO,    /* Freezes saucers; frozen ones take double damage. */
    WEAPON_TURRET,  /* Drops a turret that shoots the closest saucer. */
    WEAPON_DRONE,   /* Posts a drone that rams saucers coming close. */
    WEAPON_COUNT,
} weapon_id_t;

typedef struct {
    const char *name;
    const char *summary; /* One-line description for the armory. */
    int price;           /* Scrap, in the armory. */
    const char *icon;    /* One-letter label painted on the crate. */
    int clip;            /* Rounds per magazine. */
    float cooldown;      /* Seconds between two shots. */
    bool automatic;      /* Keeps firing while the trigger is held. */
    sfColor color;
} weapon_info_t;

typedef struct {
    bool active;
    sfVector2f position;
    sfVector2f target;
} rocket_t;

/* Room for every special weapon (the one in hand passes through too). */
#define WEAPON_STACK_MAX (WEAPON_COUNT - 1)

/* A special weapon put aside, with what is left of its ammunition. */
typedef struct {
    weapon_id_t id;
    int ammo;
    int spare;
} stowed_t;

/*
 * Special weapons pile up: a new one goes on top and is taken in hand,
 * the others wait below with their ammunition. `held` is the top one.
 */
typedef struct {
    weapon_id_t held;
    stowed_t stack[WEAPON_STACK_MAX]; /* Below `held`; last = next one. */
    int stacked;
    int cycled;    /* Weapons tried since the blaster, while swapping. */
    bool selected; /* The special weapon is in hand, not the blaster. */
    bool trigger;  /* The fire button is being held down. */
    int ammo;      /* Rounds left in the magazine. */
    int spare;     /* Full magazines in reserve. */
    float cooldown;
    float reload_timer;
    float beam; /* Railgun beam afterglow, 1 fading to 0. */
    sfVector2f beam_end;
    rocket_t rockets[MAX_ROCKETS];
} arsenal_t;

const weapon_info_t *weapon_info(weapon_id_t id);

void weapons_reset(game_t *game);
void weapons_update(game_t *game, float dt, float world_dt);

/* Draws the rockets and beam of one player's arsenal. */
void weapons_draw(const arsenal_t *arsenal, draw_t *draw);

/* Moves the rockets of `arsenal` without detonating them (online guests). */
void weapons_animate(game_t *game, float dt);

/*
 * Hands over `id` with one magazine, on top of the weapons already owned;
 * true if it was already owned and only gained a spare magazine.
 */
bool weapon_grant(game_t *game, weapon_id_t id);

/* True if the weapon is in hand or waiting in the stack. */
bool weapon_is_owned(const game_t *game, weapon_id_t id);

/* What the swap key selects next; WEAPON_NONE is the blaster. */
weapon_id_t weapon_next(const game_t *game);

/* Adds a magazine to the special weapon held; false when there is none. */
bool weapon_add_magazine(game_t *game);

/* True when the next shot comes from the special weapon. */
bool weapon_is_selected(const game_t *game);

/* Switches between the blaster and the special weapon held. */
void weapon_swap(game_t *game);

/* Fires the special weapon in hand at the crosshair. */
void weapon_fire(game_t *game);

#endif /* SS_WEAPON_H */
