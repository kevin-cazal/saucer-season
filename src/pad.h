/*
 * pad.h - Game controller: the stick moves the crosshair, buttons act.
 *
 * Which button does what is the player's choice (see controls.h); the
 * choice is kept with the settings. This module holds no SFML state: it is
 * fed one pad_state_t per frame, which makes it easy to test.
 */
#ifndef SS_PAD_H
#define SS_PAD_H

#include <SFML/System.h>

#include <stdbool.h>

#define PAD_BUTTONS   32
#define PAD_MAX_SPEED 10
#define PAD_NO_ACTION (-1)

typedef enum {
    PAD_FIRE, /* Also clicks in the menus. */
    PAD_RELOAD,
    PAD_THUNDER, /* Also leaves the shop, like the space bar. */
    PAD_SWAP,    /* Next weapon; quits to the title while paused. */
    PAD_PAUSE,   /* Pause, or back: like the escape key. */
    PAD_ACTION_COUNT,
} pad_action_t;

/* The player's choices, saved with the settings. */
typedef struct {
    int buttons[PAD_ACTION_COUNT]; /* Button of each action. */
    int speed;                     /* Crosshair speed, 1..PAD_MAX_SPEED. */
    bool assist;                   /* The crosshair tracks saucers. */
} pad_binds_t;

/* What the controller reports during one frame. */
typedef struct {
    bool connected;
    float x; /* Left stick, -1..1; down and right are positive. */
    float y;
    unsigned buttons; /* One bit per button held down. */
} pad_state_t;

typedef struct {
    unsigned held;     /* Buttons down at the previous frame. */
    bool aiming;       /* The stick, not the mouse, owns the crosshair. */
    float push;        /* How far the stick is pushed, 0..1. */
    sfVector2f cursor; /* Crosshair position while aiming. */
    int listening;     /* Action waiting for its new button, or none. */
} pad_t;

/* What happened this frame, one bit per pad_action_t. */
typedef struct {
    unsigned pressed;
    unsigned released;
    bool rebound; /* A button was just assigned: save the settings. */
} pad_events_t;

void pad_reset(pad_t *pad);
void pad_set_defaults(pad_binds_t *binds);
bool pad_binds_are_valid(const pad_binds_t *binds);
const char *pad_action_name(pad_action_t action);

/* Reads the first connected controller. */
pad_state_t pad_sample(void);

/* The next button pressed will be given to `action`. */
void pad_listen(pad_t *pad, pad_action_t action);

/*
 * Digests one frame of controller input. `mouse` is where the crosshair
 * is now; it is taken over when the stick moves.
 */
pad_events_t pad_update(pad_t *pad, pad_binds_t *binds,
                        const pad_state_t *state, sfVector2f mouse, float dt);

#endif /* SS_PAD_H */
