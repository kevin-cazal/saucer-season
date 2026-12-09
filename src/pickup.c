/*
 * pickup.c - Supply crates dropped by saucers; shoot them to collect.
 */
#include "pickup.h"

#include "game.h"
#include "text.h"

#include <math.h>
#include <string.h>

#define PICKUP_RADIUS     26.0f
#define PICKUP_FALL_SPEED 62.0f
#define PICKUP_SWAY       26.0f
#define PICKUP_SWAY_RATE  1.6f
#define CRATE_HALF        17.0f
#define CHUTE_RADIUS      30.0f
#define CHUTE_HEIGHT      46.0f
#define BOMB_DAMAGE       6
#define WEAPON_CHANCE     0.4f /* Share of crates holding a weapon. */

static const pickup_info_t PICKUP_INFOS[PICKUP_TYPE_COUNT] = {
    [PICKUP_SLOWMO] = {"TIME WARP", "T", 6.0f, {90, 220, 255, 255}},
    [PICKUP_BLAST] = {"MEGA BLAST", "B", 8.0f, {255, 150, 60, 255}},
    [PICKUP_AMMO] = {"ENDLESS AMMO", "A", 8.0f, {130, 240, 110, 255}},
    [PICKUP_BOMB] = {"EMP BOMB", "E", 0.0f, {255, 100, 220, 255}},
    [PICKUP_WEAPON] = {"WEAPON", "W", 0.0f, {40, 44, 60, 255}},
};

static const sfColor CHUTE = {245, 245, 235, 255};
static const sfColor ROPE = {230, 230, 230, 180};
static const sfColor CRATE_EDGE = {40, 40, 50, 255};
static const sfColor MAGAZINE = {255, 240, 150, 255};

const pickup_info_t *pickup_info(pickup_type_t type)
{
    return &PICKUP_INFOS[type];
}

void pickups_spawn(game_t *game, sfVector2f position)
{
    for (int i = 0; i < MAX_PICKUPS; i++) {
        pickup_t *pickup = &game->pickups[i];

        if (pickup->active) {
            continue;
        }
        pickup->active = true;
        pickup->type = (pickup_type_t)rng_int(&game->rng, 0, PICKUP_BOMB);
        pickup->weapon = WEAPON_NONE;
        if (rng_chance(&game->rng, WEAPON_CHANCE)) {
            pickup->type = PICKUP_WEAPON;
            pickup->weapon =
                (weapon_id_t)rng_int(&game->rng, 1, WEAPON_COUNT - 1);
        }
        pickup->position = position;
        pickup->anchor_x = position.x;
        pickup->age = 0.0f;
        return;
    }
}

void pickups_clear(game_t *game)
{
    memset(game->pickups, 0, sizeof(game->pickups));
}

void pickups_update(game_t *game, float dt)
{
    static const burst_t puff = {10, 120, 8, 0.5f, 100, {200, 200, 190, 200}};

    for (int i = 0; i < MAX_PICKUPS; i++) {
        pickup_t *pickup = &game->pickups[i];

        if (!pickup->active) {
            continue;
        }
        pickup->age += dt;
        pickup->position.y += PICKUP_FALL_SPEED * dt;
        pickup->position.x = pickup->anchor_x +
                             sinf(pickup->age * PICKUP_SWAY_RATE) * PICKUP_SWAY;
        if (pickup->position.y > GROUND_Y) {
            pickup->active = false;
            fx_burst(&game->fx, pickup->position, puff);
        }
    }
}

static void draw_pickup(draw_t *draw, const pickup_t *pickup)
{
    const pickup_info_t *info = pickup_info(pickup->type);
    const weapon_info_t *weapon = weapon_info(pickup->weapon);
    bool armed = (pickup->type == PICKUP_WEAPON);
    sfColor accent = armed ? weapon->color : info->color;
    sfVector2f center = pickup->position;
    sfVector2f chute = vec2(center.x, center.y - CHUTE_HEIGHT);
    sfFloatRect edge = {center.x - CRATE_HALF - 3.0f,
                        center.y - CRATE_HALF - 3.0f, CRATE_HALF * 2.0f + 6.0f,
                        CRATE_HALF * 2.0f + 6.0f};
    sfFloatRect crate = {center.x - CRATE_HALF, center.y - CRATE_HALF,
                         CRATE_HALF * 2.0f, CRATE_HALF * 2.0f};

    draw_line(draw, vec2(chute.x - CHUTE_RADIUS, chute.y),
              vec2(center.x - CRATE_HALF, center.y - CRATE_HALF), 2.0f, ROPE);
    draw_line(draw, vec2(chute.x + CHUTE_RADIUS, chute.y),
              vec2(center.x + CRATE_HALF, center.y - CRATE_HALF), 2.0f, ROPE);
    draw_sector(draw, chute, vec2(CHUTE_RADIUS, CHUTE_RADIUS * 0.8f),
                vec2(PI_F, PI_F), armed ? accent : CHUTE);
    draw_glow(draw, center, PICKUP_RADIUS * 2.2f, color_fade(accent, 0.4f));
    draw_rect(draw, edge, armed ? accent : CRATE_EDGE);
    draw_rect(draw, crate, info->color);
    text_draw(draw, armed ? weapon->icon : info->icon,
              vec2(center.x, center.y - 10.0f),
              text_style(3.0f, armed ? accent : sfWhite, TEXT_CENTER));
}

void pickups_draw(const game_t *game, draw_t *draw)
{
    for (int i = 0; i < MAX_PICKUPS; i++) {
        if (game->pickups[i].active) {
            draw_pickup(draw, &game->pickups[i]);
        }
    }
}

/* Hands over the weapon of a crate, or a spare magazine for it. */
static void collect_weapon(game_t *game, const pickup_t *pickup)
{
    const weapon_info_t *weapon = weapon_info(pickup->weapon);
    burst_t confetti = {24, 320, 8, 0.7f, 300, weapon->color};
    bool spare = weapon_grant(game, pickup->weapon);

    game_play_sound(game, SFX_PICKUP, 0.8f);
    fx_burst(&game->fx, pickup->position, confetti);
    fx_popup(&game->fx, vec2(pickup->position.x, pickup->position.y - 50.0f),
             spare ? "+1 MAGAZINE" : weapon->name, 3.0f, weapon->color);
    fx_callout(&game->fx, weapon->name, weapon->color);
}

static void collect(game_t *game, pickup_t *pickup)
{
    const pickup_info_t *info = pickup_info(pickup->type);
    burst_t confetti = {24, 320, 8, 0.7f, 300, info->color};

    pickup->active = false;
    if (pickup->type == PICKUP_WEAPON) {
        collect_weapon(game, pickup);
        return;
    }
    game->player.effects[pickup->type] =
        info->duration * player_effect_scale(&game->player);
    game_play_sound(game, SFX_PICKUP, 1.0f);
    fx_burst(&game->fx, pickup->position, confetti);
    fx_popup(&game->fx, vec2(pickup->position.x, pickup->position.y - 50.0f),
             info->name, 3.0f, info->color);
    if (pickup->type == PICKUP_AMMO && weapon_add_magazine(game)) {
        fx_popup(&game->fx,
                 vec2(pickup->position.x, pickup->position.y - 84.0f),
                 "+1 MAGAZINE", 2.5f, MAGAZINE);
    }
    if (pickup->type == PICKUP_BOMB) {
        fx_flash(&game->fx, info->color, 0.6f);
        fx_shake(&game->fx, 0.7f);
        game_play_sound(game, SFX_BIG_EXPLODE, 1.4f);
        enemies_damage_all(game, BOMB_DAMAGE);
    }
}

int pickups_shoot(game_t *game, sfVector2f point, float margin)
{
    int collected = 0;
    float reach = PICKUP_RADIUS + margin;

    for (int i = 0; i < MAX_PICKUPS; i++) {
        pickup_t *pickup = &game->pickups[i];
        float dx = point.x - pickup->position.x;
        float dy = point.y - pickup->position.y;

        if (pickup->active && dx * dx + dy * dy <= reach * reach) {
            collect(game, pickup);
            collected++;
        }
    }
    return collected;
}
