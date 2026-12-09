/*
 * pad.c - Game controller: the stick moves the crosshair, buttons act.
 */
#include "pad.h"

#include "config.h"

#include <SFML/Window.h>

#include <math.h>
#include <string.h>

#define DEAD_ZONE     0.22f
#define SPEED_STEP    130.0f /* Pixels per second, per speed setting. */
#define DEFAULT_SPEED 6
#define AXIS_RANGE    100.0f /* SFML reports axes from -100 to 100. */

/* Start is button 7 on desktop drivers and 9 in web browsers. */
#ifdef __EMSCRIPTEN__
#define START_BUTTON 9
#else
#define START_BUTTON 7
#endif

void pad_reset(pad_t *pad)
{
    memset(pad, 0, sizeof(*pad));
    pad->listening = PAD_NO_ACTION;
}

void pad_set_defaults(pad_binds_t *binds)
{
    binds->buttons[PAD_FIRE] = 0;
    binds->buttons[PAD_RELOAD] = 2;
    binds->buttons[PAD_THUNDER] = 3;
    binds->buttons[PAD_SWAP] = 1;
    binds->buttons[PAD_PAUSE] = START_BUTTON;
    binds->speed = DEFAULT_SPEED;
    binds->assist = true;
}

bool pad_binds_are_valid(const pad_binds_t *binds)
{
    for (int i = 0; i < PAD_ACTION_COUNT; i++) {
        if (binds->buttons[i] < 0 || binds->buttons[i] >= PAD_BUTTONS) {
            return false;
        }
        for (int other = 0; other < i; other++) {
            if (binds->buttons[other] == binds->buttons[i]) {
                return false;
            }
        }
    }
    return binds->speed >= 1 && binds->speed <= PAD_MAX_SPEED;
}

const char *pad_action_name(pad_action_t action)
{
    static const char *const NAMES[PAD_ACTION_COUNT] = {
        [PAD_FIRE] = "FIRE / CLICK",           [PAD_RELOAD] = "RELOAD",
        [PAD_THUNDER] = "THUNDER / NEXT WAVE", [PAD_SWAP] = "SWAP WEAPON",
        [PAD_PAUSE] = "PAUSE / BACK",
    };

    return NAMES[action];
}

pad_state_t pad_sample(void)
{
    pad_state_t state = {false, 0.0f, 0.0f, 0};

    sfJoystick_update();
    for (unsigned id = 0; id < sfJoystickCount && !state.connected; id++) {
        unsigned count = 0;

        if (!sfJoystick_isConnected(id)) {
            continue;
        }
        state.connected = true;
        state.x = sfJoystick_getAxisPosition(id, sfJoystickX) / AXIS_RANGE;
        state.y = sfJoystick_getAxisPosition(id, sfJoystickY) / AXIS_RANGE;
        count = sfJoystick_getButtonCount(id);
        for (unsigned button = 0; button < count && button < PAD_BUTTONS;
             button++) {
            if (sfJoystick_isButtonPressed(id, button)) {
                state.buttons |= 1u << button;
            }
        }
    }
    return state;
}

void pad_listen(pad_t *pad, pad_action_t action)
{
    pad->listening = (int)action;
}

/* Gives `button` to the listening action; the two actions trade buttons. */
static void rebind(pad_t *pad, pad_binds_t *binds, int button)
{
    int previous = binds->buttons[pad->listening];

    for (int i = 0; i < PAD_ACTION_COUNT; i++) {
        if (binds->buttons[i] == button) {
            binds->buttons[i] = previous;
        }
    }
    binds->buttons[pad->listening] = button;
    pad->listening = PAD_NO_ACTION;
}

/* The stick pushes the crosshair, gently near its center. */
static void move_cursor(pad_t *pad, const pad_binds_t *binds,
                        const pad_state_t *state, sfVector2f mouse, float dt)
{
    float push = hypotf(state->x, state->y);
    float scale = 0.0f;

    pad->push = 0.0f;
    if (!isfinite(push) || push <= DEAD_ZONE) {
        return;
    }
    pad->push = fminf(push, 1.0f);
    if (!pad->aiming) {
        pad->aiming = true;
        pad->cursor = mouse;
    }
    scale = fminf((push - DEAD_ZONE) / (1.0f - DEAD_ZONE), 1.0f);
    scale = scale * scale * SPEED_STEP * (float)binds->speed * dt / push;
    pad->cursor.x += state->x * scale;
    pad->cursor.y += state->y * scale;
    pad->cursor.x = fminf(fmaxf(pad->cursor.x, 0.0f), SCREEN_W);
    pad->cursor.y = fminf(fmaxf(pad->cursor.y, 0.0f), SCREEN_H);
}

static int lowest_button(unsigned buttons)
{
    int button = 0;

    while (((buttons >> button) & 1u) == 0) {
        button++;
    }
    return button;
}

pad_events_t pad_update(pad_t *pad, pad_binds_t *binds,
                        const pad_state_t *state, sfVector2f mouse, float dt)
{
    pad_events_t events = {0, 0, false};
    unsigned now = state->connected ? state->buttons : 0;
    unsigned pressed = now & ~pad->held;
    unsigned released = pad->held & ~now;

    pad->held = now;
    if (state->connected) {
        move_cursor(pad, binds, state, mouse, dt);
    } else {
        pad->aiming = false;
        pad->push = 0.0f;
    }
    if (pad->listening != PAD_NO_ACTION) {
        if (pressed != 0) {
            rebind(pad, binds, lowest_button(pressed));
            events.rebound = true;
        }
        return events; /* Nothing acts while a button is being chosen. */
    }
    for (int i = 0; i < PAD_ACTION_COUNT; i++) {
        unsigned bit = 1u << binds->buttons[i];

        events.pressed |= (pressed & bit) ? 1u << i : 0;
        events.released |= (released & bit) ? 1u << i : 0;
    }
    return events;
}
