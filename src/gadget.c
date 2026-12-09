/*
 * gadget.c - Machines left on the battlefield: turrets and kamikaze drones.
 */
#include "gadget.h"

#include "game.h"

#include <math.h>
#include <string.h>

#define TURRET_GROUND_Y  (GROUND_Y + 30.0f)
#define TURRET_GRAVITY   1400.0f
#define TURRET_RANGE     560.0f
#define TURRET_COOLDOWN  0.5f
#define TURRET_ROUNDS    24
#define TURRET_FADE      8.0f
#define TURRET_MUZZLE_Y  30.0f /* Height of the gun above the base. */
#define TURRET_FRAGILITY 2.5f  /* Beamed up that much faster than a pumpkin. */
#define DRONE_SIGHT      250.0f
#define DRONE_LEASH      420.0f /* It gives up the chase beyond this. */
#define DRONE_SPEED      620.0f
#define DRONE_FUSE       10.0f
#define DRONE_BLAST      120.0f
#define DRONE_DAMAGE     3
#define DRONE_BOB        6.0f

static const sfColor TURRET_COLOR = {150, 255, 170, 255};
static const sfColor TURRET_METAL = {96, 108, 128, 255};
static const sfColor TURRET_DARK = {50, 58, 76, 255};
static const sfColor DRONE_COLOR = {255, 150, 210, 255};
static const sfColor DRONE_ALERT = {255, 80, 80, 255};

void gadgets_reset(gadgets_t *gadgets)
{
    memset(gadgets, 0, sizeof(*gadgets));
}

/* The closest saucer worth a shot within `range`, or NULL. */
static enemy_t *closest_threat(game_t *game, sfVector2f from, float range)
{
    enemy_t *closest = NULL;
    float best = range;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *enemy = &game->enemies[i];
        float distance =
            hypotf(enemy->position.x - from.x, enemy->position.y - from.y);

        if (enemy_is_threat(enemy) && distance <= best) {
            best = distance;
            closest = enemy;
        }
    }
    return closest;
}

static int extra_damage(const game_t *game)
{
    return player_damage(&game->player) - 1;
}

static void remove_turret(game_t *game, turret_t *turret, bool violent)
{
    static const burst_t puff = {12, 150, 7, 0.5f, 120, {170, 180, 200, 220}};

    turret->state = TURRET_NONE;
    turret->claimed = false;
    if (violent) {
        fx_explosion(&game->fx, turret->position, 40.0f, TURRET_COLOR);
    } else {
        fx_burst(&game->fx, turret->position, puff);
    }
}

/* A free slot, or the oldest turret no saucer is after; NULL if none. */
static turret_t *turret_slot(game_t *game)
{
    turret_t *oldest = NULL;

    for (int i = 0; i < MAX_TURRETS; i++) {
        turret_t *turret = &game->gadgets.turrets[i];

        if (turret->state == TURRET_NONE) {
            return turret;
        }
        if (!turret->claimed && (oldest == NULL || turret->age > oldest->age)) {
            oldest = turret;
        }
    }
    if (oldest != NULL) {
        remove_turret(game, oldest, false);
    }
    return oldest;
}

bool gadgets_drop_turret(game_t *game, sfVector2f from)
{
    turret_t *turret = turret_slot(game);

    if (turret == NULL) {
        return false;
    }
    memset(turret, 0, sizeof(*turret));
    turret->state = TURRET_FALLING;
    turret->position = vec2(from.x, fminf(from.y, TURRET_GROUND_Y));
    turret->rounds = TURRET_ROUNDS;
    fx_ring(&game->fx, turret->position, 30.0f, TURRET_COLOR);
    game_play_sound(game, SFX_RELOAD, 0.7f);
    return true;
}

static void land_turret(game_t *game, turret_t *turret)
{
    static const burst_t dust = {12, 150, 8, 0.5f, 200, {150, 130, 90, 200}};

    turret->position.y = TURRET_GROUND_Y;
    turret->state = TURRET_GROUNDED;
    turret->cooldown = TURRET_COOLDOWN;
    fx_burst(&game->fx, turret->position, dust);
    fx_shake(&game->fx, 0.12f);
    game_play_sound(game, SFX_RELOAD, 0.5f);
}

static void fire_turret(game_t *game, turret_t *turret)
{
    static const burst_t sparks = {5, 200, 4, 0.25f, 0, {150, 255, 170, 255}};
    sfVector2f muzzle =
        vec2(turret->position.x, turret->position.y - TURRET_MUZZLE_Y);
    enemy_t *enemy = closest_threat(game, muzzle, TURRET_RANGE);

    if (enemy == NULL) {
        return;
    }
    turret->cooldown = TURRET_COOLDOWN;
    turret->rounds--;
    turret->flash = 1.0f;
    turret->shot = enemy->position;
    fx_burst(&game->fx, enemy->position, sparks);
    game_play_sound(game, SFX_SHOT, 1.9f);
    if (!enemy_is_shielded(enemy)) {
        enemy_damage(game, enemy, 1 + extra_damage(game));
    }
}

static void update_turret(game_t *game, turret_t *turret, float dt)
{
    turret->age += dt;
    turret->flash = math_approach(turret->flash, 0.0f, TURRET_FADE * dt);
    turret->cooldown = math_approach(turret->cooldown, 0.0f, dt);
    if (turret->state == TURRET_FALLING) {
        turret->fall_speed += TURRET_GRAVITY * dt;
        turret->position.y += turret->fall_speed * dt;
        if (turret->position.y >= TURRET_GROUND_Y && turret->dropped) {
            turret->position.y = TURRET_GROUND_Y;
            remove_turret(game, turret, true); /* Too frail for that fall. */
        } else if (turret->position.y >= TURRET_GROUND_Y) {
            land_turret(game, turret);
        }
        return;
    }
    if (turret->state != TURRET_GROUNDED) {
        return;
    }
    if (turret->rounds <= 0) {
        if (!turret->claimed) { /* Empty, it still fools a saucer. */
            remove_turret(game, turret, false);
        }
    } else if (turret->cooldown <= 0.0f) {
        fire_turret(game, turret);
    }
}

static void explode_drone(game_t *game, drone_t *drone)
{
    drone->state = DRONE_NONE;
    for (int i = 0; i < MAX_ENEMIES; i++) { /* Spares the mail balloons. */
        enemy_t *enemy = &game->enemies[i];

        if (enemy_is_threat(enemy) && !enemy_is_shielded(enemy) &&
            enemy_contains(enemy, drone->position, DRONE_BLAST)) {
            enemy_damage(game, enemy, DRONE_DAMAGE + extra_damage(game));
        }
    }
    fx_explosion(&game->fx, drone->position, DRONE_BLAST, DRONE_COLOR);
    fx_ring(&game->fx, drone->position, DRONE_BLAST, sfWhite);
    fx_shake(&game->fx, 0.4f);
    game_play_sound(game, SFX_EXPLODE, 1.2f);
}

void gadgets_post_drone(game_t *game, sfVector2f position)
{
    drone_t *slot = NULL;

    for (int i = 0; i < MAX_DRONES; i++) {
        drone_t *drone = &game->gadgets.drones[i];

        if (drone->state == DRONE_NONE) {
            slot = drone;
            break;
        }
        if (slot == NULL || drone->age > slot->age) {
            slot = drone;
        }
    }
    if (slot->state != DRONE_NONE) {
        explode_drone(game, slot);
    }
    slot->state = DRONE_WAITING;
    slot->position = position;
    slot->home = position;
    slot->age = 0.0f;
    fx_ring(&game->fx, position, 30.0f, DRONE_COLOR);
    game_play_sound(game, SFX_SHIELD, 1.9f);
}

/* Moves toward `goal`; true once it is there. */
static bool fly_drone(drone_t *drone, sfVector2f goal, float step)
{
    float dx = goal.x - drone->position.x;
    float dy = goal.y - drone->position.y;
    float distance = hypotf(dx, dy);

    if (distance <= step) {
        drone->position = goal;
        return true;
    }
    drone->position.x += dx / distance * step;
    drone->position.y += dy / distance * step;
    return false;
}

static void update_drone(game_t *game, drone_t *drone, float dt)
{
    bool diving = (drone->state == DRONE_DIVING);
    enemy_t *prey = closest_threat(game, drone->position,
                                   diving ? DRONE_LEASH : DRONE_SIGHT);

    drone->age += dt;
    if (prey == NULL) { /* Nothing around: back to its post. */
        drone->state = DRONE_WAITING;
        fly_drone(drone, drone->home, DRONE_SPEED * 0.5f * dt);
        return;
    }
    if (!diving) {
        drone->state = DRONE_DIVING;
        game_play_sound(game, SFX_ALARM, 1.8f);
    }
    fly_drone(drone, prey->position, DRONE_SPEED * dt);
    if (enemy_contains(prey, drone->position, DRONE_FUSE)) {
        explode_drone(game, drone);
    }
}

void gadgets_update(game_t *game, float dt)
{
    for (int i = 0; i < MAX_TURRETS; i++) {
        if (game->gadgets.turrets[i].state != TURRET_NONE) {
            update_turret(game, &game->gadgets.turrets[i], dt);
        }
    }
    for (int i = 0; i < MAX_DRONES; i++) {
        if (game->gadgets.drones[i].state != DRONE_NONE) {
            update_drone(game, &game->gadgets.drones[i], dt);
        }
    }
}

void gadgets_smash(game_t *game, float x, float reach)
{
    for (int i = 0; i < MAX_TURRETS; i++) {
        turret_t *turret = &game->gadgets.turrets[i];

        if (turret->state == TURRET_GROUNDED && !turret->claimed &&
            fabsf(turret->position.x - x) <= reach) {
            remove_turret(game, turret, true);
            fx_popup(&game->fx,
                     vec2(turret->position.x, turret->position.y - 70.0f),
                     "TURRET SMASHED", 2.5f, TURRET_COLOR);
        }
    }
}

static turret_t *turret_of(game_t *game, int index)
{
    if (index < MAX_PUMPKINS || index > TARGET_MAX) {
        return NULL;
    }
    return &game->gadgets.turrets[index - MAX_PUMPKINS];
}

/* Number of turrets a saucer could come for. */
static int free_turrets(const game_t *game)
{
    int count = 0;

    for (int i = 0; i < MAX_TURRETS; i++) {
        const turret_t *turret = &game->gadgets.turrets[i];

        count += (turret->state == TURRET_GROUNDED && !turret->claimed) ? 1 : 0;
    }
    return count;
}

static int claim_turret(game_t *game, int skipped)
{
    for (int i = 0; i < MAX_TURRETS; i++) {
        turret_t *turret = &game->gadgets.turrets[i];

        if (turret->state != TURRET_GROUNDED || turret->claimed) {
            continue;
        }
        if (skipped == 0) {
            turret->claimed = true;
            return MAX_PUMPKINS + i;
        }
        skipped--;
    }
    return FIELD_NO_PUMPKIN;
}

/* Every free pumpkin and every free turret has the same chance. */
int target_claim(game_t *game)
{
    int turrets = free_turrets(game);
    int pumpkins = field_free_count(&game->field);
    int roll = 0;

    if (turrets + pumpkins == 0) {
        return FIELD_NO_PUMPKIN;
    }
    roll = rng_int(&game->rng, 0, turrets + pumpkins - 1);
    if (roll < turrets) {
        return claim_turret(game, roll);
    }
    return field_claim(&game->field, &game->rng);
}

sfVector2f target_home(const game_t *game, int index)
{
    if (index >= MAX_PUMPKINS && index <= TARGET_MAX) {
        const turret_t *turret = &game->gadgets.turrets[index - MAX_PUMPKINS];

        return vec2(turret->position.x, TURRET_GROUND_Y);
    }
    return field_home(&game->field, index);
}

void target_carry(game_t *game, int index, float y)
{
    turret_t *turret = turret_of(game, index);

    if (turret == NULL) {
        field_carry(&game->field, index, y);
    } else if (turret->state != TURRET_NONE) {
        turret->state = TURRET_LIFTED;
        turret->position.y = y;
    }
}

bool target_release(game_t *game, int index)
{
    turret_t *turret = turret_of(game, index);
    bool was_lifted = false;

    if (turret == NULL) {
        return field_release(&game->field, index);
    }
    was_lifted = (turret->state == TURRET_LIFTED);
    turret->claimed = false;
    if (was_lifted) {
        turret->state = TURRET_FALLING;
        turret->fall_speed = 0.0f;
        turret->dropped = true;
    }
    return was_lifted;
}

bool target_lose(game_t *game, int index)
{
    turret_t *turret = turret_of(game, index);

    if (turret == NULL) {
        field_lose(&game->field, index);
        return true;
    }
    if (turret->state != TURRET_NONE) {
        fx_popup(&game->fx, vec2(turret->position.x, TURRET_GROUND_Y - 90.0f),
                 "THEY TOOK THE TURRET!", 2.5f, TURRET_COLOR);
    }
    turret->state = TURRET_NONE;
    turret->claimed = false;
    return false;
}

float target_fragility(int index)
{
    return (index >= MAX_PUMPKINS) ? TURRET_FRAGILITY : 1.0f;
}

bool target_in_reach(const game_t *game, float x, float reach)
{
    for (int i = 0; i < MAX_TURRETS; i++) {
        const turret_t *turret = &game->gadgets.turrets[i];

        if (turret->state == TURRET_GROUNDED && !turret->claimed &&
            fabsf(turret->position.x - x) <= reach) {
            return true;
        }
    }
    return field_has_target(&game->field, x, reach);
}

static void draw_turret(draw_t *draw, const turret_t *turret)
{
    sfVector2f base = turret->position;
    sfVector2f head = vec2(base.x, base.y - TURRET_MUZZLE_Y);
    sfVector2f legs[3] = {vec2(base.x - 22.0f, base.y + 14.0f),
                          vec2(base.x + 22.0f, base.y + 14.0f),
                          vec2(base.x, base.y - 22.0f)};
    float dx = turret->shot.x - head.x;
    float dy = turret->shot.y - head.y;
    float length = hypotf(dx, dy) + 1.0f;
    sfVector2f barrel =
        vec2(head.x + dx / length * 26.0f, head.y + dy / length * 26.0f);
    sfFloatRect gauge = {base.x - 18.0f, base.y + 18.0f,
                         36.0f * (float)turret->rounds / TURRET_ROUNDS, 4.0f};

    if (turret->age <= 0.0f || turret->flash <= 0.0f) {
        barrel = vec2(head.x, head.y - 26.0f); /* At rest: straight up. */
    }
    if (turret->flash > 0.0f) {
        draw_line(draw, barrel, turret->shot, 5.0f * turret->flash,
                  color_fade(TURRET_COLOR, turret->flash));
        draw_glow(draw, barrel, 22.0f, color_fade(TURRET_COLOR, turret->flash));
    }
    draw_triangle(draw, legs, TURRET_DARK);
    draw_line(draw, head, barrel, 8.0f, TURRET_METAL);
    draw_circle(draw, head, 13.0f, TURRET_METAL);
    draw_circle(draw, head, 6.0f,
                (turret->rounds > 0) ? TURRET_COLOR : TURRET_DARK);
    draw_rect(draw, gauge, TURRET_COLOR);
}

static void draw_drone(draw_t *draw, const drone_t *drone, float time)
{
    bool diving = (drone->state == DRONE_DIVING);
    sfColor color = diving ? DRONE_ALERT : DRONE_COLOR;
    float bob = diving ? 0.0f : sinf(time * 4.0f + drone->home.x) * DRONE_BOB;
    sfVector2f center = vec2(drone->position.x, drone->position.y + bob);
    float spin = fabsf(sinf(time * 40.0f));
    float blink = 0.5f + 0.5f * sinf(time * (diving ? 40.0f : 6.0f));

    if (!diving) {
        draw_arc(draw, drone->home, vec2(DRONE_SIGHT, 2.0f), vec2(0.0f, TAU_F),
                 color_fade(color, 0.12f));
    }
    draw_glow(draw, center, 30.0f, color_fade(color, 0.4f + 0.4f * blink));
    for (int side = -1; side <= 1; side += 2) {
        sfVector2f rotor =
            vec2(center.x + (float)side * 17.0f, center.y - 7.0f);

        draw_line(draw, center, rotor, 3.0f, TURRET_METAL);
        draw_ellipse(draw, rotor, vec2(4.0f + 9.0f * spin, 2.5f), sfWhite);
    }
    draw_ellipse(draw, center, vec2(11.0f, 8.0f), TURRET_DARK);
    draw_circle(draw, center, 4.5f, color_fade(color, 0.5f + 0.5f * blink));
}

void gadgets_draw(const gadgets_t *gadgets, draw_t *draw, float time)
{
    for (int i = 0; i < MAX_TURRETS; i++) {
        if (gadgets->turrets[i].state != TURRET_NONE) {
            draw_turret(draw, &gadgets->turrets[i]);
        }
    }
    for (int i = 0; i < MAX_DRONES; i++) {
        if (gadgets->drones[i].state != DRONE_NONE) {
            draw_drone(draw, &gadgets->drones[i], time);
        }
    }
}
