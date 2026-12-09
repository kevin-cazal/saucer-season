/*
 * weapon.c - Special weapons found in supply crates.
 */
#include "weapon.h"

#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define MUZZLE_X        (SCREEN_W * 0.5f)
#define MUZZLE_Y        (SCREEN_H + 10.0f)
#define RELOAD_TIME     0.8f
#define SCATTER_PELLETS 18
#define SCATTER_SPREAD  240.0f
#define SCATTER_MARGIN  26.0f
#define SCATTER_CORE    95.0f /* Nothing this close to the aim escapes. */
#define RAIL_LENGTH     1700.0f
#define RAIL_WIDTH      16.0f
#define RAIL_DAMAGE     5
#define RAIL_FADE       3.5f
#define RAIL_BEAMS      3
#define RAIL_FAN        0.11f /* Radians between two beams. */
#define ROCKET_SPEED    760.0f
#define ROCKET_BLAST    175.0f
#define ROCKET_DAMAGE   4
#define MINIGUN_JITTER  9.0f
#define MINIGUN_MARGIN  6.0f
#define CRYO_RADIUS     190.0f
#define CRYO_TIME       6.0f
#define CRATE_REACH     12.0f
#define TEXT_BUFFER     FX_POPUP_LENGTH

static const weapon_info_t WEAPON_INFOS[WEAPON_COUNT] = {
    [WEAPON_NONE] =
        {"BLASTER", "", 0, "", 0, 0.0f, false, {255, 255, 255, 255}},
    [WEAPON_SCATTER] = {"SCATTERGUN",
                        "HUGE CLOUD OF 18 PELLETS",
                        150,
                        "S",
                        6,
                        0.35f,
                        false,
                        {255, 170, 70, 255}},
    [WEAPON_RAIL] = {"RAILGUN",
                     "THREE BEAMS PIERCE IT ALL",
                     220,
                     "R",
                     4,
                     0.6f,
                     false,
                     {120, 230, 255, 255}},
    [WEAPON_ROCKET] = {"ROCKETS",
                       "SLOW ROCKET, HUGE BLAST",
                       250,
                       "K",
                       3,
                       0.5f,
                       false,
                       {255, 110, 90, 255}},
    [WEAPON_MINIGUN] = {"MINIGUN",
                        "HOLD THE BUTTON TO SPRAY",
                        200,
                        "M",
                        60,
                        0.07f,
                        true,
                        {255, 230, 110, 255}},
    [WEAPON_CRYO] = {"CRYO CANNON",
                     "ICE: X2 DAMAGE, SHATTERS",
                     180,
                     "C",
                     5,
                     0.5f,
                     false,
                     {170, 220, 255, 255}},
    [WEAPON_TURRET] = {"TURRETS",
                       "FRAIL AUTO-GUN AND DECOY",
                       230,
                       "T",
                       2,
                       0.4f,
                       false,
                       {150, 255, 170, 255}},
    [WEAPON_DRONE] = {"DRONES",
                      "WAITS, THEN RAMS A SAUCER",
                      210,
                      "D",
                      2,
                      0.4f,
                      false,
                      {255, 150, 210, 255}},
};

const weapon_info_t *weapon_info(weapon_id_t id)
{
    return &WEAPON_INFOS[id];
}

void weapons_reset(game_t *game)
{
    memset(&game->arsenal, 0, sizeof(game->arsenal));
}

bool weapon_is_owned(const game_t *game, weapon_id_t id)
{
    const arsenal_t *arsenal = &game->arsenal;

    for (int i = 0; i < arsenal->stacked; i++) {
        if (arsenal->stack[i].id == id) {
            return true;
        }
    }
    return id != WEAPON_NONE && arsenal->held == id;
}

/* Puts the weapon in hand at `position` of the stack (0 = bottom). */
static void stow(arsenal_t *arsenal, int position)
{
    stowed_t stowed = {arsenal->held, arsenal->ammo, arsenal->spare};

    if (arsenal->held == WEAPON_NONE || arsenal->stacked >= WEAPON_STACK_MAX) {
        return;
    }
    if (arsenal->reload_timer > 0.0f) { /* Finish the reload under way. */
        stowed.ammo = WEAPON_INFOS[arsenal->held].clip;
    }
    memmove(&arsenal->stack[position + 1], &arsenal->stack[position],
            (size_t)(arsenal->stacked - position) * sizeof(stowed));
    arsenal->stack[position] = stowed;
    arsenal->stacked++;
    arsenal->held = WEAPON_NONE;
}

/* Takes the top of the stack in hand; false when the stack is empty. */
static bool draw_next(arsenal_t *arsenal)
{
    arsenal->cooldown = 0.0f;
    arsenal->reload_timer = 0.0f;
    if (arsenal->stacked == 0) {
        arsenal->held = WEAPON_NONE;
        arsenal->selected = false;
        return false;
    }
    arsenal->stacked--;
    arsenal->held = arsenal->stack[arsenal->stacked].id;
    arsenal->ammo = arsenal->stack[arsenal->stacked].ammo;
    arsenal->spare = arsenal->stack[arsenal->stacked].spare;
    return true;
}

bool weapon_grant(game_t *game, weapon_id_t id)
{
    arsenal_t *arsenal = &game->arsenal;

    if (arsenal->held == id) {
        arsenal->spare++;
        return true;
    }
    for (int i = 0; i < arsenal->stacked; i++) {
        if (arsenal->stack[i].id == id) {
            arsenal->stack[i].spare++;
            return true;
        }
    }
    stow(arsenal, arsenal->stacked); /* The others wait underneath. */
    arsenal->held = id;
    arsenal->selected = true;
    arsenal->cycled = 0;
    arsenal->ammo = WEAPON_INFOS[id].clip;
    arsenal->spare = 0;
    arsenal->cooldown = 0.0f;
    arsenal->reload_timer = 0.0f;
    return false;
}

bool weapon_add_magazine(game_t *game)
{
    if (game->arsenal.held == WEAPON_NONE) {
        return false;
    }
    game->arsenal.spare++;
    return true;
}

bool weapon_is_selected(const game_t *game)
{
    return game->arsenal.held != WEAPON_NONE && game->arsenal.selected;
}

weapon_id_t weapon_next(const game_t *game)
{
    const arsenal_t *arsenal = &game->arsenal;

    if (!arsenal->selected) {
        return arsenal->held;
    }
    return (arsenal->cycled < arsenal->stacked)
               ? arsenal->stack[arsenal->stacked - 1].id
               : WEAPON_NONE;
}

/* Blaster, then each special weapon in turn, then the blaster again. */
void weapon_swap(game_t *game)
{
    arsenal_t *arsenal = &game->arsenal;

    if (arsenal->held == WEAPON_NONE) {
        return;
    }
    if (!arsenal->selected) {
        arsenal->selected = true;
        arsenal->cycled = 0;
    } else if (arsenal->cycled < arsenal->stacked) {
        stow(arsenal, 0); /* To the bottom: the next one comes up. */
        draw_next(arsenal);
        arsenal->cycled++;
    } else {
        arsenal->selected = false;
    }
    game_play_sound(game, SFX_RELOAD, 1.5f);
}

/* Extra damage bought in the shop also applies to special weapons. */
static int bonus_damage(const game_t *game)
{
    return player_damage(&game->player) - 1;
}

/* Reports the outcome of a shot to the player's combo and accuracy. */
static void settle(game_t *game, int hits, int kills_before, bool forgiving)
{
    int kills = game->player.kills - kills_before;
    int credited = (hits > 0) ? 1 : 0;

    player_note_shot(game, (credited > kills) ? credited : kills, forgiving);
}

/*
 * A solid blast around the crosshair, then pellets thrown far around it:
 * what stands near the aim is hit for sure, and often more than once.
 */
static int fire_scatter(game_t *game)
{
    const sfColor color = WEAPON_INFOS[WEAPON_SCATTER].color;
    int damage = 1 + bonus_damage(game);
    int hits = pickups_shoot(game, game->mouse, SCATTER_CORE);

    hits += enemies_shoot(game, game->mouse, SCATTER_CORE, damage);
    fx_ring(&game->fx, game->mouse, SCATTER_CORE, color);
    for (int i = 1; i < SCATTER_PELLETS; i++) {
        float angle = rng_range(&game->rng, 0.0f, TAU_F);
        float reach =
            rng_range(&game->rng, SCATTER_CORE * 0.5f, SCATTER_SPREAD);
        sfVector2f point = vec2(game->mouse.x + cosf(angle) * reach,
                                game->mouse.y + sinf(angle) * reach);

        fx_ring(&game->fx, point, SCATTER_MARGIN + 10.0f, color);
        hits += pickups_shoot(game, point, SCATTER_MARGIN);
        hits += enemies_shoot(game, point, SCATTER_MARGIN, damage);
    }
    fx_shake(&game->fx, 0.4f);
    fx_punch(&game->fx, 0.5f);
    game_play_sound(game, SFX_SHOT, 0.7f);
    return hits;
}

/* End of one beam of the fan; `index` 0 is the beam through the crosshair. */
static sfVector2f rail_end(sfVector2f center_end, int index)
{
    static const float SIDES[RAIL_BEAMS] = {0.0f, -1.0f, 1.0f};
    float angle = SIDES[index] * RAIL_FAN;
    float dx = center_end.x - MUZZLE_X;
    float dy = center_end.y - MUZZLE_Y;

    return vec2(MUZZLE_X + dx * cosf(angle) - dy * sinf(angle),
                MUZZLE_Y + dx * sinf(angle) + dy * cosf(angle));
}

static int fire_rail(game_t *game)
{
    arsenal_t *arsenal = &game->arsenal;
    sfVector2f muzzle = vec2(MUZZLE_X, MUZZLE_Y);
    float dx = game->mouse.x - muzzle.x;
    float dy = game->mouse.y - muzzle.y;
    float length = hypotf(dx, dy) + 1.0f;
    int hits = 0;

    arsenal->beam = 1.0f;
    arsenal->beam_end = vec2(muzzle.x + dx / length * RAIL_LENGTH,
                             muzzle.y + dy / length * RAIL_LENGTH);
    hits = pickups_shoot(game, game->mouse, RAIL_WIDTH);
    for (int i = 0; i < RAIL_BEAMS; i++) {
        hits +=
            enemies_shoot_line(game, muzzle, rail_end(arsenal->beam_end, i),
                               RAIL_WIDTH, RAIL_DAMAGE + bonus_damage(game));
    }
    fx_flash(&game->fx, WEAPON_INFOS[WEAPON_RAIL].color, 0.2f);
    fx_shake(&game->fx, 0.4f);
    fx_punch(&game->fx, 0.5f);
    game_play_sound(game, SFX_THUNDER, 1.8f);
    return hits;
}

static int fire_minigun(game_t *game)
{
    static const burst_t sparks = {2, 180, 4, 0.2f, 0, {255, 230, 110, 255}};
    sfVector2f point = vec2(
        game->mouse.x + rng_range(&game->rng, -MINIGUN_JITTER, MINIGUN_JITTER),
        game->mouse.y + rng_range(&game->rng, -MINIGUN_JITTER, MINIGUN_JITTER));
    int hits = pickups_shoot(game, point, MINIGUN_MARGIN);

    hits += enemies_shoot(game, point, MINIGUN_MARGIN, 1 + bonus_damage(game));
    fx_burst(&game->fx, point, sparks);
    fx_shake(&game->fx, 0.08f);
    game_play_sound(game, SFX_SHOT, rng_range(&game->rng, 1.5f, 1.7f));
    return hits;
}

static int fire_cryo(game_t *game)
{
    const sfColor color = WEAPON_INFOS[WEAPON_CRYO].color;
    burst_t shards = {26, 300, 6, 0.6f, 200, color};
    int hits = pickups_shoot(game, game->mouse, CRATE_REACH);

    hits += enemies_freeze(game, game->mouse, CRYO_RADIUS, CRYO_TIME);
    fx_ring(&game->fx, game->mouse, CRYO_RADIUS, color);
    fx_ring(&game->fx, game->mouse, CRYO_RADIUS * 0.6f, sfWhite);
    fx_burst(&game->fx, game->mouse, shards);
    fx_flash(&game->fx, color, 0.15f);
    game_play_sound(game, SFX_SHIELD, 1.5f);
    return hits;
}

/* Sends a rocket toward the crosshair; false when too many are flying. */
static bool launch_rocket(game_t *game)
{
    for (int i = 0; i < MAX_ROCKETS; i++) {
        rocket_t *rocket = &game->arsenal.rockets[i];

        if (rocket->active) {
            continue;
        }
        rocket->active = true;
        rocket->position = vec2(MUZZLE_X, MUZZLE_Y);
        rocket->target = game->mouse;
        fx_shake(&game->fx, 0.2f);
        game_play_sound(game, SFX_SHOT, 0.5f);
        return true;
    }
    return false;
}

/*
 * Reloads from the reserve, or throws the empty weapon away and takes
 * the next one of the stack in hand.
 */
static void handle_empty(game_t *game)
{
    arsenal_t *arsenal = &game->arsenal;
    const weapon_info_t *info = &WEAPON_INFOS[arsenal->held];
    char text[TEXT_BUFFER];

    if (arsenal->ammo > 0) {
        return;
    }
    if (arsenal->spare > 0) {
        arsenal->spare--;
        arsenal->reload_timer = RELOAD_TIME;
        game_play_sound(game, SFX_RELOAD, 1.0f);
        return;
    }
    snprintf(text, sizeof(text), "%s EMPTY", info->name);
    fx_popup(&game->fx, vec2(game->mouse.x, game->mouse.y + 60.0f), text, 2.5f,
             info->color);
    game_play_sound(game, SFX_EMPTY, 1.0f);
    if (draw_next(arsenal) && arsenal->cycled > arsenal->stacked) {
        arsenal->cycled = arsenal->stacked;
    }
}

/* Fires the weapon in hand; false if the shot could not leave. */
static bool shoot(game_t *game, weapon_id_t held)
{
    int kills_before = game->player.kills;

    switch (held) {
    case WEAPON_ROCKET:
        return launch_rocket(game);
    case WEAPON_TURRET:
        return gadgets_drop_turret(game, game->mouse);
    case WEAPON_DRONE:
        gadgets_post_drone(game, game->mouse);
        break;
    case WEAPON_SCATTER:
        settle(game, fire_scatter(game), kills_before, false);
        break;
    case WEAPON_RAIL:
        settle(game, fire_rail(game), kills_before, false);
        break;
    case WEAPON_MINIGUN:
        settle(game, fire_minigun(game), kills_before, true);
        break;
    default:
        settle(game, fire_cryo(game), kills_before, false);
        break;
    }
    return true;
}

void weapon_fire(game_t *game)
{
    arsenal_t *arsenal = &game->arsenal;
    const weapon_info_t *info = &WEAPON_INFOS[arsenal->held];

    if (arsenal->cooldown > 0.0f || arsenal->reload_timer > 0.0f ||
        !shoot(game, arsenal->held)) {
        return;
    }
    arsenal->cooldown = info->cooldown;
    arsenal->ammo--;
    game->player.recoil = 1.0f;
    handle_empty(game);
}

static void explode_rocket(game_t *game, rocket_t *rocket)
{
    int kills_before = game->player.kills;
    int hits = pickups_shoot(game, rocket->target, ROCKET_BLAST);

    rocket->active = false;
    hits += enemies_shoot(game, rocket->target, ROCKET_BLAST,
                          ROCKET_DAMAGE + bonus_damage(game));
    fx_explosion(&game->fx, rocket->target, ROCKET_BLAST,
                 WEAPON_INFOS[WEAPON_ROCKET].color);
    fx_ring(&game->fx, rocket->target, ROCKET_BLAST, sfWhite);
    fx_shake(&game->fx, 0.6f);
    fx_punch(&game->fx, 0.6f);
    game_play_sound(game, SFX_BIG_EXPLODE, 1.3f);
    settle(game, hits, kills_before, false);
}

static void update_rocket(game_t *game, rocket_t *rocket, float dt)
{
    static const burst_t smoke = {1, 40, 7, 0.5f, -60, {220, 210, 200, 200}};
    float dx = rocket->target.x - rocket->position.x;
    float dy = rocket->target.y - rocket->position.y;
    float distance = hypotf(dx, dy);
    float step = ROCKET_SPEED * dt;

    if (distance <= step) {
        explode_rocket(game, rocket);
        return;
    }
    rocket->position.x += dx / distance * step;
    rocket->position.y += dy / distance * step;
    fx_mute_recording(&game->fx, true); /* Each machine draws its own. */
    fx_burst(&game->fx, rocket->position, smoke);
    fx_mute_recording(&game->fx, false);
}

void weapons_update(game_t *game, float dt, float world_dt)
{
    arsenal_t *arsenal = &game->arsenal;

    arsenal->cooldown = math_approach(arsenal->cooldown, 0.0f, dt);
    arsenal->beam = math_approach(arsenal->beam, 0.0f, RAIL_FADE * dt);
    if (arsenal->reload_timer > 0.0f) {
        arsenal->reload_timer -= dt;
        if (arsenal->reload_timer <= 0.0f) {
            arsenal->reload_timer = 0.0f;
            arsenal->ammo = WEAPON_INFOS[arsenal->held].clip;
        }
    }
    if (arsenal->trigger && weapon_is_selected(game) &&
        WEAPON_INFOS[arsenal->held].automatic) {
        weapon_fire(game);
    }
    for (int i = 0; i < MAX_ROCKETS; i++) {
        if (arsenal->rockets[i].active) {
            update_rocket(game, &arsenal->rockets[i], world_dt);
        }
    }
}

static void draw_rocket(draw_t *draw, const rocket_t *rocket)
{
    const sfColor color = WEAPON_INFOS[WEAPON_ROCKET].color;
    float dx = rocket->target.x - rocket->position.x;
    float dy = rocket->target.y - rocket->position.y;
    float length = hypotf(dx, dy) + 1.0f;
    sfVector2f ahead = vec2(dx / length, dy / length);
    sfVector2f side = vec2(-ahead.y, ahead.x);
    sfVector2f center = rocket->position;
    sfVector2f body[3] = {
        vec2(center.x + ahead.x * 18.0f, center.y + ahead.y * 18.0f),
        vec2(center.x - ahead.x * 12.0f + side.x * 7.0f,
             center.y - ahead.y * 12.0f + side.y * 7.0f),
        vec2(center.x - ahead.x * 12.0f - side.x * 7.0f,
             center.y - ahead.y * 12.0f - side.y * 7.0f)};

    draw_glow(draw,
              vec2(center.x - ahead.x * 14.0f, center.y - ahead.y * 14.0f),
              26.0f, color_fade(color, 0.8f));
    draw_triangle(draw, body, sfWhite);
    draw_circle(draw, rocket->target, 5.0f, color_fade(color, 0.7f));
}

void weapons_draw(const arsenal_t *arsenal, draw_t *draw)
{
    sfVector2f muzzle = vec2(MUZZLE_X, MUZZLE_Y);

    for (int i = 0; i < RAIL_BEAMS && arsenal->beam > 0.0f; i++) {
        sfVector2f end = rail_end(arsenal->beam_end, i);

        draw_line(
            draw, muzzle, end, 22.0f * arsenal->beam,
            color_fade(WEAPON_INFOS[WEAPON_RAIL].color, 0.7f * arsenal->beam));
        draw_line(draw, muzzle, end, 6.0f * arsenal->beam,
                  color_fade(sfWhite, arsenal->beam));
    }
    for (int i = 0; i < MAX_ROCKETS; i++) {
        if (arsenal->rockets[i].active) {
            draw_rocket(draw, &arsenal->rockets[i]);
        }
    }
}

void weapons_animate(game_t *game, float dt)
{
    static const burst_t smoke = {1, 40, 7, 0.5f, -60, {220, 210, 200, 200}};
    const arsenal_t *arsenals[2] = {&game->arsenal, &game->partner.arsenal};

    (void)dt;
    for (int seat = 0; seat < 2; seat++) {
        for (int i = 0; i < MAX_ROCKETS; i++) {
            if (arsenals[seat]->rockets[i].active) {
                fx_burst(&game->fx, arsenals[seat]->rockets[i].position, smoke);
            }
        }
    }
}
