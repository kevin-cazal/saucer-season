/*
 * fx.c - Visual juice: particles, shockwaves, floating texts, screen shake
 * and full-screen flashes.
 */
#include "fx.h"

#include "config.h"
#include "text.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define SHAKE_DECAY      1.6f
#define SHAKE_AMPLITUDE  22.0f
#define SHAKE_FREQ_X     53.0f
#define SHAKE_FREQ_Y     47.0f
#define FLASH_DECAY      2.5f
#define PARTICLE_DRAG    1.5f
#define RING_LIFETIME    0.35f
#define RING_THICKNESS   5.0f
#define POPUP_LIFETIME   1.0f
#define POPUP_RISE_SPEED 45.0f
#define POPUP_FADE_START 0.4f
#define POP_TIME         0.14f /* Duration of the pop-in overshoot. */
#define POPUP_POP        0.7f
#define CALLOUT_LIFETIME 1.5f
#define CALLOUT_SCALE    7.0f
#define CALLOUT_POP      0.9f
#define CALLOUT_Y        118.0f
#define CALLOUT_FADE     0.3f
#define PUNCH_DECAY      6.0f
#define PUNCH_ZOOM       0.03f
#define WRECK_GRAVITY    520.0f
#define WRECK_SMOKE_RATE 0.03f
#define WRECK_CRASH_Y    (GROUND_Y + 24.0f)
#define BOLT_LIFETIME    0.28f
#define BOLT_SEGMENTS    9
#define BOLT_JITTER      20.0f
#define BOLT_FLICKER     40.0f
#define POPUP_MARGIN     8.0f
#define POPUP_MIN_Y      60.0f

static const sfColor FIRE_CORE = {255, 240, 190, 255};
static const sfColor FIRE_EDGE = {255, 150, 40, 255};
static const sfColor SMOKE = {70, 70, 80, 170};
static const sfColor DUST = {150, 130, 90, 200};
static const sfColor BOLT_CORE = {255, 255, 255, 255};
static const sfColor BOLT_HALO = {120, 190, 255, 255};

void fx_init(fx_t *fx, uint32_t seed)
{
    memset(fx, 0, sizeof(*fx));
    rng_seed(&fx->rng, seed);
}

static void update_particles(fx_t *fx, float dt)
{
    for (size_t i = 0; i < FX_MAX_PARTICLES; i++) {
        particle_t *particle = &fx->particles[i];

        if (particle->life <= 0.0f) {
            continue;
        }
        particle->life -= dt;
        particle->velocity.x -= particle->velocity.x * PARTICLE_DRAG * dt;
        particle->velocity.y -= particle->velocity.y * PARTICLE_DRAG * dt;
        particle->velocity.y += particle->gravity * dt;
        particle->position.x += particle->velocity.x * dt;
        particle->position.y += particle->velocity.y * dt;
    }
}

static void crash_wreck(fx_t *fx, wreck_t *wreck)
{
    burst_t dust = {12, 240, wreck->radius * 0.4f, 0.7f, 300, DUST};
    burst_t fire = {10, 200, wreck->radius * 0.4f, 0.4f, -80, FIRE_EDGE};

    wreck->active = false;
    fx_burst(fx, wreck->position, dust);
    fx_burst(fx, wreck->position, fire);
    fx_ring(fx, wreck->position, wreck->radius * 2.0f, FIRE_CORE);
    fx_shake(fx, 0.12f);
}

static void update_wrecks(fx_t *fx, float dt)
{
    for (size_t i = 0; i < FX_MAX_WRECKS; i++) {
        wreck_t *wreck = &fx->wrecks[i];
        burst_t smoke = {1, 30, wreck->radius * 0.7f, 0.9f, -50, SMOKE};
        burst_t flame = {1, 40, wreck->radius * 0.4f, 0.3f, 0, FIRE_EDGE};

        if (!wreck->active) {
            continue;
        }
        wreck->velocity.y += WRECK_GRAVITY * dt;
        wreck->position.x += wreck->velocity.x * dt;
        wreck->position.y += wreck->velocity.y * dt;
        wreck->angle += wreck->spin * dt;
        wreck->smoke_timer -= dt;
        if (wreck->smoke_timer <= 0.0f) {
            wreck->smoke_timer = WRECK_SMOKE_RATE;
            fx_burst(fx, wreck->position, smoke);
            fx_burst(fx, wreck->position, flame);
        }
        if (wreck->position.y > WRECK_CRASH_Y) {
            crash_wreck(fx, wreck);
        }
    }
}

void fx_update(fx_t *fx, float dt)
{
    fx->time += dt;
    fx->punch = math_approach(fx->punch, 0.0f, PUNCH_DECAY * dt);
    fx->callout.life -= dt;
    update_wrecks(fx, dt);
    for (size_t i = 0; i < FX_MAX_BOLTS; i++) {
        fx->bolts[i].life -= dt;
    }
    fx->trauma = math_approach(fx->trauma, 0.0f, SHAKE_DECAY * dt);
    fx->flash = math_approach(fx->flash, 0.0f, FLASH_DECAY * dt);
    update_particles(fx, dt);
    for (size_t i = 0; i < FX_MAX_RINGS; i++) {
        fx->rings[i].life -= dt;
    }
    for (size_t i = 0; i < FX_MAX_POPUPS; i++) {
        popup_t *popup = &fx->popups[i];

        if (popup->life > 0.0f) {
            popup->life -= dt;
            popup->position.y -= POPUP_RISE_SPEED * dt;
        }
    }
}

static void draw_particles(const fx_t *fx, draw_t *draw)
{
    for (size_t i = 0; i < FX_MAX_PARTICLES; i++) {
        const particle_t *particle = &fx->particles[i];
        float remaining = particle->life / particle->lifetime;
        float half = particle->size * (0.4f + 0.6f * remaining) * 0.5f;
        sfFloatRect rect = {particle->position.x - half,
                            particle->position.y - half, half * 2.0f,
                            half * 2.0f};

        if (particle->life > 0.0f) {
            draw_rect(draw, rect,
                      color_fade(particle->color, remaining * 2.0f));
        }
    }
}

static void draw_rings(const fx_t *fx, draw_t *draw)
{
    for (size_t i = 0; i < FX_MAX_RINGS; i++) {
        const ring_t *ring = &fx->rings[i];
        float remaining = ring->life / ring->lifetime;
        float radius = ring->radius * (1.0f - remaining * remaining);

        if (ring->life > 0.0f) {
            draw_arc(draw, ring->position,
                     vec2(radius, RING_THICKNESS * remaining),
                     vec2(0.0f, TAU_F), color_fade(ring->color, remaining));
        }
    }
}

static void draw_wrecks(const fx_t *fx, draw_t *draw)
{
    for (size_t i = 0; i < FX_MAX_WRECKS; i++) {
        const wreck_t *wreck = &fx->wrecks[i];
        sfVector2f radii = vec2(wreck->radius, wreck->radius * 0.36f);

        if (wreck->active) {
            draw_glow(draw, wreck->position, wreck->radius * 1.6f,
                      color_fade(FIRE_EDGE, 0.5f));
            draw_ellipse_rotated(draw, wreck->position, radii, wreck->angle,
                                 color_lerp(wreck->color, sfBlack, 0.45f));
        }
    }
}

/* Jagged line whose shape flickers several times during its life. */
static void draw_bolt(draw_t *draw, const bolt_t *bolt)
{
    float opacity = bolt->life / BOLT_LIFETIME;
    sfVector2f previous = bolt->from;
    rng_t rng;

    rng_seed(&rng, bolt->seed + (uint32_t)(bolt->life * BOLT_FLICKER));
    for (int i = 1; i <= BOLT_SEGMENTS; i++) {
        float t = (float)i / (float)BOLT_SEGMENTS;
        sfVector2f point = vec2(math_lerp(bolt->from.x, bolt->to.x, t),
                                math_lerp(bolt->from.y, bolt->to.y, t));

        if (i < BOLT_SEGMENTS) {
            point.x += rng_range(&rng, -BOLT_JITTER, BOLT_JITTER);
            point.y += rng_range(&rng, -BOLT_JITTER, BOLT_JITTER);
        }
        draw_line(draw, previous, point, 10.0f,
                  color_fade(BOLT_HALO, opacity * 0.6f));
        draw_line(draw, previous, point, 4.0f, color_fade(BOLT_CORE, opacity));
        previous = point;
    }
}

/* Size factor of a text that pops in: overshoots, then settles at 1. */
static float pop_scale(float age, float overshoot)
{
    float remaining = math_clamp(1.0f - age / POP_TIME, 0.0f, 1.0f);

    return 1.0f + overshoot * remaining;
}

static void draw_popups(const fx_t *fx, draw_t *draw)
{
    for (size_t i = 0; i < FX_MAX_POPUPS; i++) {
        const popup_t *popup = &fx->popups[i];
        float opacity = math_clamp(popup->life / POPUP_FADE_START, 0.0f, 1.0f);
        float scale =
            popup->scale * pop_scale(POPUP_LIFETIME - popup->life, POPUP_POP);
        text_style_t style =
            text_style(scale, color_fade(popup->color, opacity), TEXT_CENTER);

        if (popup->life > 0.0f) {
            text_draw(draw, popup->text, popup->position, style);
        }
    }
}

void fx_draw(const fx_t *fx, draw_t *draw)
{
    draw_wrecks(fx, draw);
    draw_particles(fx, draw);
    draw_rings(fx, draw);
    for (size_t i = 0; i < FX_MAX_BOLTS; i++) {
        if (fx->bolts[i].life > 0.0f) {
            draw_bolt(draw, &fx->bolts[i]);
        }
    }
    draw_popups(fx, draw);
}

void fx_draw_overlay(const fx_t *fx, draw_t *draw)
{
    const callout_t *callout = &fx->callout;
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};
    float opacity = math_clamp(callout->life / CALLOUT_FADE, 0.0f, 1.0f);
    float scale = CALLOUT_SCALE *
                  pop_scale(CALLOUT_LIFETIME - callout->life, CALLOUT_POP);

    if (fx->flash > 0.0f) {
        draw_rect(draw, screen, color_fade(fx->flash_color, fx->flash));
    }
    if (callout->life > 0.0f) {
        text_draw(draw, callout->text, vec2(SCREEN_W * 0.5f, CALLOUT_Y),
                  text_style(scale, color_fade(callout->color, opacity),
                             TEXT_CENTER));
    }
}

fx_event_t *fx_record(fx_t *fx, fx_event_kind_t kind)
{
    fx_log_t *log = &fx->log;
    fx_event_t *event = NULL;

    if (!log->recording || log->muted > 0 || log->count >= FX_MAX_EVENTS) {
        return NULL;
    }
    event = &log->events[log->count++];
    memset(event, 0, sizeof(*event));
    event->kind = kind;
    return event;
}

void fx_mute_recording(fx_t *fx, bool muted)
{
    fx->log.muted += muted ? 1 : -1;
}

void fx_burst(fx_t *fx, sfVector2f position, burst_t burst)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_BURST);

    if (event != NULL) {
        event->values[0] = position.x;
        event->values[1] = position.y;
        event->values[2] = burst.speed;
        event->values[3] = burst.size;
        event->values[4] = burst.lifetime;
        event->values[5] = burst.gravity;
        event->number = burst.count;
        event->color = burst.color;
    }
    for (int i = 0; i < burst.count; i++) {
        particle_t *particle = &fx->particles[fx->next_particle];
        float angle = rng_range(&fx->rng, 0.0f, TAU_F);
        float speed = burst.speed * rng_range(&fx->rng, 0.2f, 1.0f);

        fx->next_particle = (fx->next_particle + 1) % FX_MAX_PARTICLES;
        particle->position = position;
        particle->velocity = vec2(cosf(angle) * speed, sinf(angle) * speed);
        particle->lifetime = burst.lifetime * rng_range(&fx->rng, 0.5f, 1.0f);
        particle->life = particle->lifetime;
        particle->size = burst.size * rng_range(&fx->rng, 0.5f, 1.0f);
        particle->gravity = burst.gravity;
        particle->color = burst.color;
    }
}

void fx_ring(fx_t *fx, sfVector2f position, float radius, sfColor color)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_RING);
    ring_t *ring = &fx->rings[fx->next_ring];

    if (event != NULL) {
        event->values[0] = position.x;
        event->values[1] = position.y;
        event->values[2] = radius;
        event->color = color;
    }
    fx->next_ring = (fx->next_ring + 1) % FX_MAX_RINGS;
    ring->position = position;
    ring->radius = radius;
    ring->lifetime = RING_LIFETIME;
    ring->life = RING_LIFETIME;
    ring->color = color;
}

void fx_explosion(fx_t *fx, sfVector2f position, float radius, sfColor color)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_EXPLOSION);
    int amount = (int)(radius * 0.5f);
    burst_t debris = {amount, radius * 9.0f, radius * 0.28f, 0.9f, 600, color};
    burst_t fire = {amount, radius * 6.0f, radius * 0.4f, 0.5f, 0, FIRE_EDGE};
    burst_t core = {amount / 2, radius * 3.0f, radius * 0.5f, 0.3f,
                    0,          FIRE_CORE};
    burst_t smoke = {amount / 2, radius * 2.0f, radius * 0.6f,
                     1.3f,       -60,           SMOKE};

    if (event != NULL) {
        event->values[0] = position.x;
        event->values[1] = position.y;
        event->values[2] = radius;
        event->color = color;
    }
    fx_mute_recording(fx, true);
    fx_burst(fx, position, smoke);
    fx_burst(fx, position, debris);
    fx_burst(fx, position, fire);
    fx_burst(fx, position, core);
    fx_ring(fx, position, radius * 2.6f, FIRE_CORE);
    fx_mute_recording(fx, false);
}

void fx_popup(fx_t *fx, sfVector2f position, const char *text, float scale,
              sfColor color)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_POPUP);
    popup_t *popup = &fx->popups[fx->next_popup];
    float half_width = 0.0f;

    if (event != NULL) {
        event->values[0] = position.x;
        event->values[1] = position.y;
        event->values[2] = scale;
        event->color = color;
        snprintf(event->text, sizeof(event->text), "%s", text);
    }
    fx->next_popup = (fx->next_popup + 1) % FX_MAX_POPUPS;
    snprintf(popup->text, sizeof(popup->text), "%s", text);
    half_width = text_width(popup->text, scale) * 0.5f + POPUP_MARGIN;
    position.x = math_clamp(position.x, half_width, SCREEN_W - half_width);
    position.y = math_clamp(position.y, POPUP_MIN_Y, SCREEN_H);
    popup->position = position;
    popup->life = POPUP_LIFETIME;
    popup->scale = scale;
    popup->color = color;
}

void fx_wreck(fx_t *fx, sfVector2f position, sfVector2f velocity, float radius,
              sfColor color)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_WRECK);
    wreck_t *wreck = &fx->wrecks[fx->next_wreck];

    if (event != NULL) {
        event->values[0] = position.x;
        event->values[1] = position.y;
        event->values[2] = velocity.x;
        event->values[3] = velocity.y;
        event->values[4] = radius;
        event->color = color;
    }
    fx->next_wreck = (fx->next_wreck + 1) % FX_MAX_WRECKS;
    wreck->active = true;
    wreck->position = position;
    wreck->velocity = velocity;
    wreck->angle = 0.0f;
    wreck->spin = rng_range(&fx->rng, -7.0f, 7.0f);
    wreck->radius = radius;
    wreck->smoke_timer = 0.0f;
    wreck->color = color;
}

void fx_bolt(fx_t *fx, sfVector2f from, sfVector2f to)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_BOLT);
    bolt_t *bolt = &fx->bolts[fx->next_bolt];

    if (event != NULL) {
        event->values[0] = from.x;
        event->values[1] = from.y;
        event->values[2] = to.x;
        event->values[3] = to.y;
    }
    fx->next_bolt = (fx->next_bolt + 1) % FX_MAX_BOLTS;
    bolt->from = from;
    bolt->to = to;
    bolt->life = BOLT_LIFETIME;
    bolt->seed = (uint32_t)rng_int(&fx->rng, 1, 1 << 20);
}

void fx_callout(fx_t *fx, const char *text, sfColor color)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_CALLOUT);

    if (event != NULL) {
        event->color = color;
        snprintf(event->text, sizeof(event->text), "%s", text);
    }
    snprintf(fx->callout.text, sizeof(fx->callout.text), "%s", text);
    fx->callout.life = CALLOUT_LIFETIME;
    fx->callout.color = color;
}

void fx_punch(fx_t *fx, float amount)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_PUNCH);

    if (event != NULL) {
        event->values[0] = amount;
    }
    fx->punch = math_clamp(fx->punch + amount, 0.0f, 1.0f);
}

void fx_shake(fx_t *fx, float trauma)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_SHAKE);

    if (event != NULL) {
        event->values[0] = trauma;
    }
    fx->trauma = math_clamp(fx->trauma + trauma, 0.0f, 1.0f);
}

void fx_flash(fx_t *fx, sfColor color, float strength)
{
    fx_event_t *event = fx_record(fx, FX_EVENT_FLASH);

    if (event != NULL) {
        event->values[0] = strength;
        event->color = color;
    }
    fx->flash = math_clamp(strength, 0.0f, 1.0f);
    fx->flash_color = color;
}

sfVector2f fx_shake_offset(const fx_t *fx)
{
    float strength = fx->trauma * fx->trauma * SHAKE_AMPLITUDE;

    if (fx->shake_disabled) {
        strength = 0.0f;
    }
    return vec2(sinf(fx->time * SHAKE_FREQ_X) * strength,
                cosf(fx->time * SHAKE_FREQ_Y) * strength);
}

float fx_zoom(const fx_t *fx)
{
    return 1.0f - fx->punch * PUNCH_ZOOM;
}

void fx_replay(fx_t *fx, const fx_event_t *event)
{
    const float *v = event->values;
    burst_t burst = {event->number, v[2], v[3], v[4], v[5], event->color};

    switch (event->kind) {
    case FX_EVENT_BURST:
        fx_burst(fx, vec2(v[0], v[1]), burst);
        break;
    case FX_EVENT_RING:
        fx_ring(fx, vec2(v[0], v[1]), v[2], event->color);
        break;
    case FX_EVENT_EXPLOSION:
        fx_explosion(fx, vec2(v[0], v[1]), v[2], event->color);
        break;
    case FX_EVENT_POPUP:
        fx_popup(fx, vec2(v[0], v[1]), event->text, v[2], event->color);
        break;
    case FX_EVENT_WRECK:
        fx_wreck(fx, vec2(v[0], v[1]), vec2(v[2], v[3]), v[4], event->color);
        break;
    case FX_EVENT_BOLT:
        fx_bolt(fx, vec2(v[0], v[1]), vec2(v[2], v[3]));
        break;
    case FX_EVENT_CALLOUT:
        fx_callout(fx, event->text, event->color);
        break;
    case FX_EVENT_SHAKE:
        fx_shake(fx, v[0]);
        break;
    case FX_EVENT_PUNCH:
        fx_punch(fx, v[0]);
        break;
    case FX_EVENT_FLASH:
        fx_flash(fx, event->color, v[0]);
        break;
    default:
        break;
    }
}
