/*
 * fx.h - Visual juice: particles, shockwaves, floating texts, screen shake
 * and full-screen flashes. Purely cosmetic; never affects gameplay.
 */
#ifndef SS_FX_H
#define SS_FX_H

#include "draw.h"
#include "util.h"

#include <stdbool.h>

#define FX_MAX_PARTICLES  1536
#define FX_MAX_RINGS      16
#define FX_MAX_POPUPS     24
#define FX_POPUP_LENGTH   28
#define FX_MAX_WRECKS     12
#define FX_MAX_BOLTS      8
#define FX_CALLOUT_LENGTH 32

typedef struct {
    sfVector2f position;
    sfVector2f velocity;
    float life; /* Seconds left; the slot is free when <= 0. */
    float lifetime;
    float size;
    float gravity;
    sfColor color;
} particle_t;

typedef struct {
    sfVector2f position;
    float life;
    float lifetime;
    float radius;
    sfColor color;
} ring_t;

typedef struct {
    char text[FX_POPUP_LENGTH];
    sfVector2f position;
    float life;
    float scale;
    sfColor color;
} popup_t;

/* Burning hull that tumbles down and crashes on the ground. */
typedef struct {
    bool active;
    sfVector2f position;
    sfVector2f velocity;
    float angle;
    float spin;
    float radius;
    float smoke_timer;
    sfColor color;
} wreck_t;

/* Lightning bolt between two points. */
typedef struct {
    sfVector2f from;
    sfVector2f to;
    float life;
    uint32_t seed;
} bolt_t;

/* Big announcement in the middle of the screen. */
typedef struct {
    char text[FX_CALLOUT_LENGTH];
    float life;
    sfColor color;
} callout_t;

/* Parameters of a radial particle burst. */
typedef struct {
    int count;
    float speed;
    float size;
    float lifetime;
    float gravity;
    sfColor color;
} burst_t;

/*
 * Effects can be recorded as events, to be replayed on another machine
 * during an online game (see fx_replay()).
 */
#define FX_MAX_EVENTS   192
#define FX_EVENT_VALUES 6

typedef enum {
    FX_EVENT_BURST,     /* x, y, speed, size, lifetime, gravity; count. */
    FX_EVENT_RING,      /* x, y, radius. */
    FX_EVENT_EXPLOSION, /* x, y, radius. */
    FX_EVENT_POPUP,     /* x, y, scale; text. */
    FX_EVENT_WRECK,     /* x, y, velocity x, velocity y, radius. */
    FX_EVENT_BOLT,      /* from x, from y, to x, to y. */
    FX_EVENT_CALLOUT,   /* text. */
    FX_EVENT_SHAKE,     /* trauma. */
    FX_EVENT_PUNCH,     /* amount. */
    FX_EVENT_FLASH,     /* strength. */
    FX_EVENT_SOUND,     /* pitch; number is the sound id. Not an effect. */
    FX_EVENT_KIND_COUNT,
} fx_event_kind_t;

typedef struct {
    fx_event_kind_t kind;
    float values[FX_EVENT_VALUES];
    int number;
    sfColor color;
    char text[FX_CALLOUT_LENGTH];
} fx_event_t;

typedef struct {
    fx_event_t events[FX_MAX_EVENTS];
    int count;
    bool recording; /* Effects are appended to `events` as they happen. */
    int muted;      /* Recording is suspended while this is positive. */
} fx_log_t;

typedef struct {
    fx_log_t log;
    particle_t particles[FX_MAX_PARTICLES];
    ring_t rings[FX_MAX_RINGS];
    popup_t popups[FX_MAX_POPUPS];
    wreck_t wrecks[FX_MAX_WRECKS];
    bolt_t bolts[FX_MAX_BOLTS];
    callout_t callout;
    size_t next_wreck;
    size_t next_bolt;
    size_t next_particle;
    size_t next_ring;
    size_t next_popup;
    rng_t rng;
    float time;
    float trauma; /* Screen shake intensity, 0..1. */
    float punch;  /* Camera zoom kick, 0..1. */
    float flash;  /* Full-screen flash opacity, 0..1. */
    sfColor flash_color;
    bool shake_disabled; /* Accessibility option. */
} fx_t;

void fx_init(fx_t *fx, uint32_t seed);
void fx_update(fx_t *fx, float dt);

/* Draws wrecks, particles, bolts, rings and popups in the shaken view. */
void fx_draw(const fx_t *fx, draw_t *draw);

/* Draws the flash and the callout; call it with the unshaken view. */
void fx_draw_overlay(const fx_t *fx, draw_t *draw);

void fx_burst(fx_t *fx, sfVector2f position, burst_t burst);
void fx_ring(fx_t *fx, sfVector2f position, float radius, sfColor color);

/* Fireball, sparks, smoke and shockwave sized for an object of `radius`. */
void fx_explosion(fx_t *fx, sfVector2f position, float radius, sfColor color);

void fx_popup(fx_t *fx, sfVector2f position, const char *text, float scale,
              sfColor color);
void fx_wreck(fx_t *fx, sfVector2f position, sfVector2f velocity, float radius,
              sfColor color);
void fx_bolt(fx_t *fx, sfVector2f from, sfVector2f to);

/* Replaces the current announcement. */
void fx_callout(fx_t *fx, const char *text, sfColor color);
void fx_shake(fx_t *fx, float trauma);

/* Kicks the camera zoom; see fx_zoom(). */
void fx_punch(fx_t *fx, float amount);
void fx_flash(fx_t *fx, sfColor color, float strength);

/*
 * Appends an event to the log if it is recording; returns the slot to fill
 * in, or NULL. Events beyond FX_MAX_EVENTS per batch are dropped.
 */
fx_event_t *fx_record(fx_t *fx, fx_event_kind_t kind);

/* Suspends / resumes recording, for purely cosmetic local effects. */
void fx_mute_recording(fx_t *fx, bool muted);

/* Plays back a recorded effect (FX_EVENT_SOUND is left to the caller). */
void fx_replay(fx_t *fx, const fx_event_t *event);

/* Current camera offset caused by the screen shake. */
sfVector2f fx_shake_offset(const fx_t *fx);

/* Current view size factor (1 = normal, below 1 = zoomed in). */
float fx_zoom(const fx_t *fx);

#endif /* SS_FX_H */
