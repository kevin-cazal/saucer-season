/*
 * field.h - The pumpkin patch: the player's lives.
 *
 * Abductor saucers claim a pumpkin, lift it with their tractor beam and fly
 * away with it. Destroying the saucer in time drops the pumpkin back home.
 */
#ifndef SS_FIELD_H
#define SS_FIELD_H

#include "config.h"
#include "draw.h"
#include "fx.h"
#include "util.h"

#define FIELD_NO_PUMPKIN (-1)

typedef enum {
    PUMPKIN_GROUNDED,
    PUMPKIN_LIFTED,
    PUMPKIN_FALLING,
    PUMPKIN_LOST,
} pumpkin_state_t;

typedef struct {
    pumpkin_state_t state;
    sfVector2f position;
    sfVector2f home;
    float fall_speed;
    float squash; /* Landing bounce, 1 fading to 0. */
    float hop;    /* Victory hop time left, in seconds. */
    bool claimed; /* An abductor is on its way to this pumpkin. */
} pumpkin_t;

typedef struct {
    pumpkin_t pumpkins[MAX_PUMPKINS];
    int count; /* Pumpkins in play this run, 1..MAX_PUMPKINS. */
} field_t;

/* Plants `count` fresh pumpkins, centered on the screen. */
void field_reset(field_t *field, int count);
void field_update(field_t *field, fx_t *fx, float dt);
void field_draw(const field_t *field, draw_t *draw, float time);

/* Number of pumpkins that are not lost yet. */
int field_alive_count(const field_t *field);

/* True when no pumpkin is lost. */
bool field_is_full(const field_t *field);

/* True while at least one pumpkin is held in a tractor beam. */
bool field_under_attack(const field_t *field);

/* Reserves a free grounded pumpkin; returns FIELD_NO_PUMPKIN if none. */
/* Grounded pumpkins no saucer is after. */
int field_free_count(const field_t *field);

int field_claim(field_t *field, rng_t *rng);

sfVector2f field_home(const field_t *field, int index);

/* Moves a claimed pumpkin to height `y`, held by a tractor beam. */
void field_carry(field_t *field, int index, float y);

/* Frees a claim; a lifted pumpkin falls home. True if it was lifted. */
bool field_release(field_t *field, int index);

void field_lose(field_t *field, int index);

/* True when a free grounded pumpkin sits within `reach` of abscissa `x`. */
bool field_has_target(const field_t *field, float x, float reach);

/*
 * Destroys the free grounded pumpkin within `reach` of abscissa `x`, if any.
 * Returns its index, or FIELD_NO_PUMPKIN.
 */
int field_smash(field_t *field, float x, float reach);

/* Makes the surviving pumpkins hop with joy. */
void field_cheer(field_t *field);

/* Regrows one lost pumpkin; returns false when none is lost. */
bool field_replant(field_t *field);

#endif /* SS_FIELD_H */
