/*
 * field.c - The pumpkin patch: the player's lives.
 */
#include "field.h"

#include <math.h>

#define FIELD_SPACING   200.0f
#define FIELD_HOME_Y    (GROUND_Y + 34.0f)
#define FALL_GRAVITY    1400.0f
#define PUMPKIN_RADIUS  26.0f
#define PUMPKIN_SQUASH  0.78f
#define LOBE_OFFSET     0.45f
#define GLOW_PULSE_RATE 3.0f
#define SQUASH_DECAY    3.0f
#define SQUASH_AMOUNT   0.35f
#define SQUASH_WOBBLE   14.0f
#define HOP_TIME        0.5f
#define HOP_HEIGHT      26.0f
#define HOP_STAGGER     0.12f
#define PANIC_SHIVER    3.0f

static const sfColor PUMPKIN_ORANGE = {240, 130, 30, 255};
static const sfColor PUMPKIN_SHADE = {200, 90, 20, 255};
static const sfColor PUMPKIN_STEM = {70, 120, 50, 255};
static const sfColor PUMPKIN_GLOW = {255, 220, 90, 255};
static const sfColor PUMPKIN_HOLE = {35, 50, 30, 255};

void field_reset(field_t *field, int count)
{
    float first_x = SCREEN_W * 0.5f - FIELD_SPACING * (float)(count - 1) * 0.5f;

    field->count = count;
    for (int i = 0; i < MAX_PUMPKINS; i++) {
        pumpkin_t *pumpkin = &field->pumpkins[i];

        pumpkin->state = (i < count) ? PUMPKIN_GROUNDED : PUMPKIN_LOST;
        pumpkin->home = vec2(first_x + FIELD_SPACING * (float)i, FIELD_HOME_Y);
        pumpkin->position = pumpkin->home;
        pumpkin->fall_speed = 0.0f;
        pumpkin->squash = 0.0f;
        pumpkin->hop = 0.0f;
        pumpkin->claimed = false;
    }
}

static void land(pumpkin_t *pumpkin, fx_t *fx)
{
    static const burst_t dust = {14, 160, 9, 0.6f, 200, {150, 130, 90, 200}};

    pumpkin->position = pumpkin->home;
    pumpkin->state = PUMPKIN_GROUNDED;
    pumpkin->squash = 1.0f;
    fx_burst(fx, pumpkin->home, dust);
    fx_shake(fx, 0.15f);
}

void field_update(field_t *field, fx_t *fx, float dt)
{
    for (int i = 0; i < field->count; i++) {
        pumpkin_t *pumpkin = &field->pumpkins[i];

        pumpkin->squash =
            math_approach(pumpkin->squash, 0.0f, SQUASH_DECAY * dt);
        pumpkin->hop = math_approach(pumpkin->hop, 0.0f, dt);
        if (pumpkin->state != PUMPKIN_FALLING) {
            continue;
        }
        pumpkin->fall_speed += FALL_GRAVITY * dt;
        pumpkin->position.y += pumpkin->fall_speed * dt;
        if (pumpkin->position.y >= pumpkin->home.y) {
            land(pumpkin, fx);
        }
    }
}

static void draw_calm_face(draw_t *draw, sfVector2f center, sfColor glow)
{
    sfVector2f left_eye[3] = {vec2(center.x - 13.0f, center.y - 2.0f),
                              vec2(center.x - 5.0f, center.y - 2.0f),
                              vec2(center.x - 9.0f, center.y - 10.0f)};
    sfVector2f right_eye[3] = {vec2(center.x + 5.0f, center.y - 2.0f),
                               vec2(center.x + 13.0f, center.y - 2.0f),
                               vec2(center.x + 9.0f, center.y - 10.0f)};
    sfFloatRect mouth = {center.x - 10.0f, center.y + 5.0f, 20.0f, 4.0f};

    draw_triangle(draw, left_eye, glow);
    draw_triangle(draw, right_eye, glow);
    draw_rect(draw, mouth, glow);
}

/* Wide round eyes and a gaping mouth, for pumpkins in danger. */
static void draw_scared_face(draw_t *draw, sfVector2f center, sfColor glow)
{
    draw_circle(draw, vec2(center.x - 9.0f, center.y - 5.0f), 5.5f, glow);
    draw_circle(draw, vec2(center.x + 9.0f, center.y - 5.0f), 5.5f, glow);
    draw_ellipse(draw, vec2(center.x, center.y + 8.0f), vec2(6.0f, 7.0f), glow);
}

static void draw_pumpkin(draw_t *draw, const pumpkin_t *pumpkin, float time)
{
    bool scared = pumpkin->claimed || pumpkin->state == PUMPKIN_LIFTED ||
                  pumpkin->state == PUMPKIN_FALLING;
    float wobble =
        sinf(pumpkin->squash * SQUASH_WOBBLE) * pumpkin->squash * SQUASH_AMOUNT;
    float hop_phase = pumpkin->hop / HOP_TIME; /* Above 1: still waiting. */
    float hop = (hop_phase < 1.0f) ? sinf(hop_phase * PI_F) * HOP_HEIGHT : 0.0f;
    float pulse =
        0.75f + 0.25f * sinf(time * GLOW_PULSE_RATE + pumpkin->home.x);
    sfVector2f center = vec2(pumpkin->position.x, pumpkin->position.y - hop);
    sfVector2f lobe = vec2(PUMPKIN_RADIUS * 0.7f * (1.0f + wobble),
                           PUMPKIN_RADIUS * PUMPKIN_SQUASH * (1.0f - wobble));
    float offset = PUMPKIN_RADIUS * LOBE_OFFSET * (1.0f + wobble);
    sfFloatRect stem = {center.x - 3.0f, center.y - lobe.y - 8.0f, 6.0f, 10.0f};

    if (scared) {
        center.x += sinf(time * 60.0f) * PANIC_SHIVER;
    }
    draw_rect(draw, stem, PUMPKIN_STEM);
    draw_ellipse(draw, vec2(center.x - offset, center.y), lobe, PUMPKIN_SHADE);
    draw_ellipse(draw, vec2(center.x + offset, center.y), lobe, PUMPKIN_SHADE);
    draw_ellipse(draw, center, lobe, PUMPKIN_ORANGE);
    if (scared) {
        draw_scared_face(draw, center, color_fade(PUMPKIN_GLOW, pulse));
    } else {
        draw_calm_face(draw, center, color_fade(PUMPKIN_GLOW, pulse));
    }
}

void field_draw(const field_t *field, draw_t *draw, float time)
{
    for (int i = 0; i < field->count; i++) {
        const pumpkin_t *pumpkin = &field->pumpkins[i];
        sfVector2f hole = vec2(pumpkin->home.x, pumpkin->home.y + 16.0f);

        draw_ellipse(draw, hole, vec2(34.0f, 9.0f), PUMPKIN_HOLE);
        if (pumpkin->state != PUMPKIN_LOST) {
            draw_pumpkin(draw, pumpkin, time);
        }
    }
}

int field_alive_count(const field_t *field)
{
    int alive = 0;

    for (int i = 0; i < MAX_PUMPKINS; i++) {
        if (field->pumpkins[i].state != PUMPKIN_LOST) {
            alive++;
        }
    }
    return alive;
}

bool field_is_full(const field_t *field)
{
    return field_alive_count(field) == field->count;
}

bool field_under_attack(const field_t *field)
{
    for (int i = 0; i < MAX_PUMPKINS; i++) {
        if (field->pumpkins[i].state == PUMPKIN_LIFTED) {
            return true;
        }
    }
    return false;
}

int field_free_count(const field_t *field)
{
    int count = 0;

    for (int i = 0; i < field->count; i++) {
        const pumpkin_t *pumpkin = &field->pumpkins[i];

        count += (pumpkin->state == PUMPKIN_GROUNDED && !pumpkin->claimed);
    }
    return count;
}

int field_claim(field_t *field, rng_t *rng)
{
    int start = rng_int(rng, 0, field->count - 1);

    for (int i = 0; i < field->count; i++) {
        int index = (start + i) % field->count;
        pumpkin_t *pumpkin = &field->pumpkins[index];

        if (pumpkin->state == PUMPKIN_GROUNDED && !pumpkin->claimed) {
            pumpkin->claimed = true;
            return index;
        }
    }
    return FIELD_NO_PUMPKIN;
}

sfVector2f field_home(const field_t *field, int index)
{
    if (index < 0 || index >= MAX_PUMPKINS) {
        return vec2(SCREEN_W * 0.5f, GROUND_Y); /* Never trust the network. */
    }
    return field->pumpkins[index].home;
}

void field_carry(field_t *field, int index, float y)
{
    pumpkin_t *pumpkin = &field->pumpkins[index];

    pumpkin->state = PUMPKIN_LIFTED;
    pumpkin->position.y = y;
}

bool field_release(field_t *field, int index)
{
    pumpkin_t *pumpkin = &field->pumpkins[index];
    bool was_lifted = (pumpkin->state == PUMPKIN_LIFTED);

    pumpkin->claimed = false;
    if (was_lifted) {
        pumpkin->state = PUMPKIN_FALLING;
        pumpkin->fall_speed = 0.0f;
    }
    return was_lifted;
}

void field_lose(field_t *field, int index)
{
    pumpkin_t *pumpkin = &field->pumpkins[index];

    pumpkin->state = PUMPKIN_LOST;
    pumpkin->claimed = false;
}

/* Index of the free grounded pumpkin near `x`, or FIELD_NO_PUMPKIN. */
static int find_target(const field_t *field, float x, float reach)
{
    for (int i = 0; i < field->count; i++) {
        const pumpkin_t *pumpkin = &field->pumpkins[i];

        if (pumpkin->state == PUMPKIN_GROUNDED && !pumpkin->claimed &&
            fabsf(pumpkin->home.x - x) <= reach) {
            return i;
        }
    }
    return FIELD_NO_PUMPKIN;
}

bool field_has_target(const field_t *field, float x, float reach)
{
    return find_target(field, x, reach) != FIELD_NO_PUMPKIN;
}

int field_smash(field_t *field, float x, float reach)
{
    int index = find_target(field, x, reach);

    if (index != FIELD_NO_PUMPKIN) {
        field->pumpkins[index].state = PUMPKIN_LOST;
    }
    return index;
}

void field_cheer(field_t *field)
{
    for (int i = 0; i < field->count; i++) {
        field->pumpkins[i].hop = HOP_TIME + HOP_STAGGER * (float)i;
    }
}

bool field_replant(field_t *field)
{
    for (int i = 0; i < field->count; i++) {
        pumpkin_t *pumpkin = &field->pumpkins[i];

        if (pumpkin->state == PUMPKIN_LOST) {
            pumpkin->state = PUMPKIN_GROUNDED;
            pumpkin->position = pumpkin->home;
            return true;
        }
    }
    return false;
}
