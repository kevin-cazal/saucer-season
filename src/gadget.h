/*
 * gadget.h - Machines left on the battlefield: turrets and kamikaze drones.
 *
 * A turret falls straight down from where it was dropped, then shoots the
 * closest saucer. Saucers make no difference between a turret and a
 * pumpkin: both are "targets" they can lift away or bomb, so a turret is
 * also a decoy - a frail one: beams take it fast, bombs break it from far
 * and it does not survive a fall from a beam. A drone hovers where it was sent
 * and rams the first saucer that comes close.
 */
#ifndef SS_GADGET_H
#define SS_GADGET_H

#include "draw.h"

#include <stdbool.h>

#define MAX_TURRETS 4
#define MAX_DRONES  4

/* Largest target index: pumpkins first, then turrets. */
#define TARGET_MAX (MAX_PUMPKINS + MAX_TURRETS - 1)

typedef struct game game_t;

typedef enum {
    TURRET_NONE,
    TURRET_FALLING,
    TURRET_GROUNDED,
    TURRET_LIFTED, /* In a tractor beam. */
    TURRET_STATE_COUNT,
} turret_state_t;

typedef struct {
    turret_state_t state;
    sfVector2f position;
    float fall_speed;
    float cooldown;
    float age;       /* The oldest one makes room for a new one. */
    float flash;     /* Tracer of the last shot, 1 fading to 0. */
    sfVector2f shot; /* Where the last shot landed. */
    int rounds;      /* Shots left before it folds. */
    bool claimed;    /* A saucer is coming for it. */
    bool dropped;    /* Let go by a beam: it will break on landing. */
} turret_t;

typedef enum {
    DRONE_NONE,
    DRONE_WAITING,
    DRONE_DIVING,
    DRONE_STATE_COUNT,
} drone_state_t;

typedef struct {
    drone_state_t state;
    sfVector2f position;
    sfVector2f home; /* Where it was sent, and where it waits. */
    float age;
} drone_t;

typedef struct {
    turret_t turrets[MAX_TURRETS];
    drone_t drones[MAX_DRONES];
} gadgets_t;

void gadgets_reset(gadgets_t *gadgets);
void gadgets_update(game_t *game, float dt);
void gadgets_draw(const gadgets_t *gadgets, draw_t *draw, float time);

/* Drops a turret from `from`; false if no turret can make room for it. */
bool gadgets_drop_turret(game_t *game, sfVector2f from);

/* Posts a drone at `position`; the oldest one blows up to make room. */
void gadgets_post_drone(game_t *game, sfVector2f position);

/* Destroys the free turrets standing within `reach` of `x` (bombs). */
void gadgets_smash(game_t *game, float x, float reach);

/*
 * Targets, as saucers see them: a pumpkin or a turret, by index.
 * target_claim() returns FIELD_NO_PUMPKIN when nothing is left to take.
 */
int target_claim(game_t *game);
sfVector2f target_home(const game_t *game, int index);
void target_carry(game_t *game, int index, float y);

/* Lets go of a target; true if it was in the air and now falls back. */
bool target_release(game_t *game, int index);

/* The target is gone for good; true if it was a pumpkin. */
bool target_lose(game_t *game, int index);

/* How much faster than a pumpkin a tractor beam takes this target. */
float target_fragility(int index);

/* True if a free target stands within `reach` of `x`. */
bool target_in_reach(const game_t *game, float x, float reach);

#endif /* SS_GADGET_H */
