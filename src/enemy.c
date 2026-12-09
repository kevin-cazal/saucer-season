/*
 * enemy.c - Saucers and other flying targets: data, behavior and damage.
 */
#include "enemy.h"

#include "achievement.h"
#include "boss.h"
#include "game.h"

#include <math.h>
#include <string.h>

#define SPAWN_MARGIN        50.0f
#define SPAWN_MIN_Y         90.0f
#define SPAWN_MAX_Y         380.0f
#define FLIGHT_MIN_Y        70.0f
#define FLIGHT_MAX_Y        420.0f
#define HIT_FLASH_DECAY     5.0f
#define BOUNCE_MIN_DELAY    0.35f
#define BOUNCE_MAX_DELAY    1.0f
#define BOUNCE_CLIMB        0.9f /* Vertical speed, relative to the type's. */
#define ABDUCT_CRUISE_Y     210.0f
#define ABDUCT_HOVER_Y      (GROUND_Y - 150.0f)
#define ABDUCT_DROP_SPEED   150.0f
#define ABDUCT_LIFT_SPEED   170.0f
#define ABDUCT_BEAM_TIME    2.4f
#define ABDUCT_HOLD_OFFSET  44.0f /* Pumpkin position under the saucer. */
#define ABDUCT_SAVE_SCORE   150
#define BALLOON_SWAY        22.0f
#define BALLOON_MIN_X       150.0f
#define BALLOON_MAX_X       (SCREEN_W - 150.0f)
#define BOSS_BASE_HP        40
#define MINI_LAUNCH_SPEED   (-90.0f)
#define CLOAK_RATE          1.7f
#define CLOAK_MIN_OPACITY   0.1f
#define SHIELD_RECHARGE     3.5f
#define BOMBER_MIN_Y        90.0f
#define BOMBER_MAX_Y        190.0f
#define BOMBER_PAYLOAD      2
#define BOMBER_RELOAD       1.6f
#define BOMBER_AIM          8.0f /* Drop when this close above a pumpkin. */
#define BOMB_GRAVITY        240.0f
#define BOMB_REACH          60.0f
#define BOMB_BLAST          44.0f
#define GADGET_FRAILTY      2.0f /* Bombs break turrets from further. */
#define TRAIL_RATE          14.0f
#define KILL_HITSTOP        0.04f
#define FROZEN_DAMAGE_SCALE 2
#define BOSS_FREEZE_SCALE   0.4f /* Bosses thaw much faster. */
#define SHATTER_RADIUS      110.0f
#define SHATTER_DAMAGE      2
#define FINAL_KILL_HITSTOP  0.45f
#define WRECK_LAUNCH        (-140.0f)
#define OFFSCREEN_MARGIN    70.0f

static const enemy_info_t ENEMY_INFOS[ENEMY_TYPE_COUNT] = {
    [ENEMY_SCOUT] = {30,
                     0.7f,
                     170,
                     26,
                     2.2f,
                     1,
                     100,
                     5,
                     {150, 160, 180, 255},
                     {110, 230, 255, 255}},
    [ENEMY_DARTER] = {24,
                      0.7f,
                      250,
                      0,
                      0,
                      1,
                      150,
                      8,
                      {200, 90, 200, 255},
                      {255, 180, 255, 255}},
    [ENEMY_TANK] = {42,
                    0.7f,
                    105,
                    10,
                    1.2f,
                    3,
                    300,
                    15,
                    {90, 110, 90, 255},
                    {255, 120, 90, 255}},
    [ENEMY_SPLITTER] = {34,
                        0.7f,
                        150,
                        46,
                        1.6f,
                        1,
                        200,
                        10,
                        {70, 150, 170, 255},
                        {170, 255, 140, 255}},
    [ENEMY_MINI] = {16,
                    0.75f,
                    290,
                    0,
                    0,
                    1,
                    75,
                    4,
                    {90, 170, 190, 255},
                    {190, 255, 160, 255}},
    [ENEMY_GOLD] = {18,
                    0.75f,
                    420,
                    70,
                    5.0f,
                    1,
                    1000,
                    50,
                    {255, 200, 50, 255},
                    {255, 250, 200, 255}},
    [ENEMY_ABDUCTOR] = {32,
                        0.7f,
                        210,
                        0,
                        0,
                        2,
                        250,
                        12,
                        {190, 60, 60, 255},
                        {255, 230, 120, 255}},
    [ENEMY_CLOAKER] = {28,
                       0.7f,
                       190,
                       30,
                       1.8f,
                       1,
                       250,
                       10,
                       {120, 90, 170, 255},
                       {200, 160, 255, 255}},
    [ENEMY_SHIELDED] = {30,
                        0.7f,
                        160,
                        20,
                        2.0f,
                        1,
                        300,
                        12,
                        {70, 110, 180, 255},
                        {120, 220, 255, 255}},
    [ENEMY_BOMBER] = {38,
                      0.7f,
                      120,
                      8,
                      1.0f,
                      2,
                      350,
                      15,
                      {120, 96, 72, 255},
                      {255, 170, 60, 255}},
    [ENEMY_BOMB] =
        {13, 1.0f, 0, 0, 0, 1, 150, 3, {60, 60, 72, 255}, {255, 80, 60, 255}},
    [ENEMY_BALLOON] = {28,
                       1.25f,
                       70,
                       0,
                       0,
                       1,
                       0,
                       0,
                       {235, 70, 80, 255},
                       {250, 250, 250, 255}},
    [ENEMY_GENERATOR] = {22,
                         1.0f,
                         0,
                         0,
                         0,
                         2,
                         200,
                         8,
                         {60, 80, 120, 255},
                         {110, 220, 255, 255}},
    [ENEMY_DECOY] = {120,
                     0.55f,
                     0,
                     0,
                     0,
                     1,
                     0,
                     0,
                     {90, 70, 130, 255},
                     {200, 130, 255, 255}},
    [ENEMY_BOSS] = {120,
                    0.55f,
                    0,
                    0,
                    0,
                    BOSS_BASE_HP,
                    5000,
                    200,
                    {110, 100, 140, 255},
                    {255, 90, 120, 255}},
};

const enemy_info_t *enemy_info(enemy_type_t type)
{
    return &ENEMY_INFOS[type];
}

static enemy_t *find_free_slot(game_t *game)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (!game->enemies[i].active) {
            return &game->enemies[i];
        }
    }
    return NULL;
}

/* Puts a freshly spawned enemy at the entry point of its type. */
static void place_enemy(game_t *game, enemy_t *enemy)
{
    const enemy_info_t *info = enemy_info(enemy->type);
    float speed = info->speed * game->wave.speed_scale;
    float direction = rng_chance(&game->rng, 0.5f) ? 1.0f : -1.0f;
    float margin = info->radius + SPAWN_MARGIN;

    if (enemy->type == ENEMY_BALLOON) {
        enemy->anchor = rng_range(&game->rng, BALLOON_MIN_X, BALLOON_MAX_X);
        enemy->position = vec2(enemy->anchor, GROUND_Y);
        enemy->velocity = vec2(0.0f, -info->speed);
        return;
    }
    if (enemy->type == ENEMY_BOSS) {
        boss_place(game, enemy);
        return;
    }
    if (enemy->type == ENEMY_GENERATOR || enemy->type == ENEMY_DECOY) {
        return; /* Positioned by the boss that deploys them. */
    }
    enemy->position.x = (direction > 0.0f) ? -margin : SCREEN_W + margin;
    enemy->position.y = rng_range(&game->rng, SPAWN_MIN_Y, SPAWN_MAX_Y);
    if (enemy->type == ENEMY_BOMBER) {
        enemy->position.y = rng_range(&game->rng, BOMBER_MIN_Y, BOMBER_MAX_Y);
    }
    enemy->anchor = enemy->position.y;
    enemy->velocity = vec2(direction * speed, 0.0f);
    enemy->counter = (enemy->type == ENEMY_SHIELDED) ? 1 : 0;
}

enemy_t *enemy_spawn(game_t *game, enemy_type_t type)
{
    enemy_t *enemy = find_free_slot(game);
    int pumpkin = FIELD_NO_PUMPKIN;

    if (enemy == NULL) {
        return NULL;
    }
    if (type == ENEMY_ABDUCTOR) {
        pumpkin = target_claim(game);
        if (pumpkin == FIELD_NO_PUMPKIN) {
            type = ENEMY_SCOUT; /* Nothing left to steal: just fly by. */
        }
    }
    memset(enemy, 0, sizeof(*enemy));
    enemy->active = true;
    enemy->type = type;
    enemy->hp = enemy_info(type)->hp;
    enemy->max_hp = enemy->hp;
    enemy->pumpkin = pumpkin;
    enemy->phase = rng_range(&game->rng, 0.0f, TAU_F);
    place_enemy(game, enemy);
    return enemy;
}

void enemy_spawn_minis(game_t *game, sfVector2f position)
{
    float speed = enemy_info(ENEMY_MINI)->speed * game->wave.speed_scale;

    for (int side = -1; side <= 1; side += 2) {
        enemy_t *mini = enemy_spawn(game, ENEMY_MINI);

        if (mini != NULL) {
            mini->position = position;
            mini->velocity = vec2((float)side * speed, MINI_LAUNCH_SPEED);
        }
    }
}

static void update_cruiser(enemy_t *enemy, float dt)
{
    const enemy_info_t *info = enemy_info(enemy->type);
    float swing = sinf(enemy->age * info->bob_rate + enemy->phase);

    enemy->position.x += enemy->velocity.x * dt;
    enemy->position.y = enemy->anchor + swing * info->bob_height;
}

static void update_bouncer(game_t *game, enemy_t *enemy, float dt)
{
    float climb = enemy_info(enemy->type)->speed * BOUNCE_CLIMB;

    enemy->timer -= dt;
    if (enemy->timer <= 0.0f) {
        enemy->velocity.y = rng_range(&game->rng, -climb, climb);
        enemy->timer =
            rng_range(&game->rng, BOUNCE_MIN_DELAY, BOUNCE_MAX_DELAY);
    }
    enemy->position.x += enemy->velocity.x * dt;
    enemy->position.y += enemy->velocity.y * dt;
    if (enemy->position.y < FLIGHT_MIN_Y && enemy->velocity.y < 0.0f) {
        enemy->velocity.y = -enemy->velocity.y;
    }
    if (enemy->position.y > FLIGHT_MAX_Y && enemy->velocity.y > 0.0f) {
        enemy->velocity.y = -enemy->velocity.y;
    }
}

/* The abductor escaped with its pumpkin. */
static void finish_abduction(game_t *game, enemy_t *enemy)
{
    sfVector2f home = target_home(game, enemy->pumpkin);

    enemy->active = false;
    if (target_lose(game, enemy->pumpkin)) {
        player_lose_pumpkin(game, home, "PUMPKIN LOST!");
    }
}

static void update_abductor_beam(game_t *game, enemy_t *enemy, float dt)
{
    sfVector2f home = target_home(game, enemy->pumpkin);
    float hold_y = enemy->position.y + ABDUCT_HOLD_OFFSET;
    float pull = dt * player_beam_scale(&game->player) *
                 target_fragility(enemy->pumpkin);

    if (enemy->state == ABDUCT_BEAM) {
        float progress = 0.0f;

        enemy->timer -= pull;
        progress = 1.0f - enemy->timer / ABDUCT_BEAM_TIME;
        hold_y = math_lerp(home.y, hold_y, progress * progress);
        if (enemy->timer <= 0.0f) {
            enemy->state = ABDUCT_ASCEND;
        }
    } else {
        enemy->position.y -= ABDUCT_LIFT_SPEED * pull;
    }
    target_carry(game, enemy->pumpkin, hold_y);
    if (enemy->position.y < -OFFSCREEN_MARGIN) {
        finish_abduction(game, enemy);
    }
}

static void update_abductor(game_t *game, enemy_t *enemy, float dt)
{
    float speed = enemy_info(enemy->type)->speed * game->wave.speed_scale;
    float target_x = target_home(game, enemy->pumpkin).x;

    switch (enemy->state) {
    case ABDUCT_APPROACH:
        enemy->position.x =
            math_approach(enemy->position.x, target_x, speed * dt);
        enemy->position.y = math_approach(enemy->position.y, ABDUCT_CRUISE_Y,
                                          speed * 0.5f * dt);
        if (enemy->position.x == target_x) {
            enemy->state = ABDUCT_DESCEND;
        }
        break;
    case ABDUCT_DESCEND:
        enemy->position.y = math_approach(enemy->position.y, ABDUCT_HOVER_Y,
                                          ABDUCT_DROP_SPEED * dt);
        if (enemy->position.y == ABDUCT_HOVER_Y) {
            enemy->state = ABDUCT_BEAM;
            enemy->timer = ABDUCT_BEAM_TIME;
            game_play_sound(game, SFX_ALARM, 1.0f);
        }
        break;
    default:
        update_abductor_beam(game, enemy, dt);
        break;
    }
}

void enemy_drop_bomb(game_t *game, sfVector2f position)
{
    enemy_t *bomb = enemy_spawn(game, ENEMY_BOMB);

    if (bomb != NULL) {
        bomb->position = vec2(position.x, position.y + 20.0f);
        bomb->velocity = vec2(0.0f, 30.0f);
        game_play_sound(game, SFX_BOMB_DROP, 1.0f);
    }
}

static void update_bomber(game_t *game, enemy_t *enemy, float dt)
{
    update_cruiser(enemy, dt);
    enemy->timer -= dt;
    if (enemy->timer > 0.0f || enemy->counter >= BOMBER_PAYLOAD ||
        !target_in_reach(game, enemy->position.x, BOMBER_AIM)) {
        return;
    }
    enemy_drop_bomb(game, enemy->position);
    enemy->counter++;
    enemy->timer = BOMBER_RELOAD;
}

static void update_bomb(game_t *game, enemy_t *bomb, float dt)
{
    int smashed = FIELD_NO_PUMPKIN;

    bomb->velocity.y += BOMB_GRAVITY * dt;
    bomb->position.y += bomb->velocity.y * dt;
    if (bomb->position.y < GROUND_Y + 20.0f) {
        return;
    }
    bomb->active = false;
    fx_explosion(&game->fx, bomb->position, BOMB_BLAST,
                 enemy_info(ENEMY_BOMB)->dome);
    fx_shake(&game->fx, 0.4f);
    game_play_sound(game, SFX_EXPLODE, 0.8f);
    gadgets_smash(game, bomb->position.x, BOMB_REACH * GADGET_FRAILTY);
    smashed = field_smash(&game->field, bomb->position.x, BOMB_REACH);
    if (smashed != FIELD_NO_PUMPKIN) {
        player_lose_pumpkin(game, field_home(&game->field, smashed),
                            "PUMPKIN SMASHED!");
    }
}

/* Shielded saucers cruise while their shield recharges. */
static void update_shielded(enemy_t *enemy, float dt)
{
    update_cruiser(enemy, dt);
    enemy->timer -= dt;
    if (enemy->counter == 0 && enemy->timer <= 0.0f) {
        enemy->counter = 1;
    }
}

static void update_balloon(enemy_t *enemy, float dt)
{
    enemy->position.y += enemy->velocity.y * dt;
    enemy->position.x =
        enemy->anchor + sinf(enemy->age + enemy->phase) * BALLOON_SWAY;
}

/* True once an enemy has left the screen on the side it was heading to. */
static bool has_escaped(const enemy_t *enemy)
{
    float margin = enemy_info(enemy->type)->radius + OFFSCREEN_MARGIN;

    if (enemy->type == ENEMY_BALLOON) {
        return enemy->position.y < -margin;
    }
    if (enemy->type == ENEMY_ABDUCTOR || enemy->type == ENEMY_BOSS ||
        enemy->type == ENEMY_BOMB) {
        return false; /* These leave through their own state machine. */
    }
    return (enemy->velocity.x > 0.0f &&
            enemy->position.x > SCREEN_W + margin) ||
           (enemy->velocity.x < 0.0f && enemy->position.x < -margin);
}

/* Leaves a few glowing exhaust particles behind flying saucers. */
static void emit_trail(game_t *game, const enemy_t *enemy, float dt)
{
    const enemy_info_t *info = enemy_info(enemy->type);
    burst_t exhaust = {
        1,     20, info->radius * 0.22f,
        0.45f, 0,  color_fade(info->dome, 0.6f * enemy_opacity(enemy))};
    sfVector2f tail = vec2(enemy->position.x, enemy->position.y + 6.0f);

    if (enemy->type == ENEMY_BALLOON || enemy->type == ENEMY_BOMB ||
        enemy->type == ENEMY_DECOY ||
        (enemy->type == ENEMY_BOSS && boss_is_hidden(enemy))) {
        return;
    }
    if (rng_chance(&game->rng, TRAIL_RATE * dt)) {
        fx_mute_recording(&game->fx, true); /* Each machine draws its own. */
        fx_burst(&game->fx, tail, exhaust);
        fx_mute_recording(&game->fx, false);
    }
}

static void update_enemy(game_t *game, enemy_t *enemy, float dt)
{
    enemy->hit_flash =
        math_approach(enemy->hit_flash, 0.0f, HIT_FLASH_DECAY * dt);
    if (enemy->frozen > 0.0f) {
        enemy->frozen -= dt; /* Frozen solid: time stands still for it. */
        return;
    }
    enemy->age += dt;
    switch (enemy->type) {
    case ENEMY_DARTER:
    case ENEMY_MINI:
        update_bouncer(game, enemy, dt);
        break;
    case ENEMY_ABDUCTOR:
        update_abductor(game, enemy, dt);
        break;
    case ENEMY_BALLOON:
        update_balloon(enemy, dt);
        break;
    case ENEMY_BOSS:
        boss_update(game, enemy, dt);
        break;
    case ENEMY_GENERATOR:
        boss_update_generator(game, enemy);
        break;
    case ENEMY_DECOY:
        boss_update_decoy(game, enemy);
        break;
    case ENEMY_SHIELDED:
        update_shielded(enemy, dt);
        break;
    case ENEMY_BOMBER:
        update_bomber(game, enemy, dt);
        break;
    case ENEMY_BOMB:
        update_bomb(game, enemy, dt);
        break;
    default:
        update_cruiser(enemy, dt);
        break;
    }
    if (enemy->active) {
        emit_trail(game, enemy, dt);
        enemy->active = !has_escaped(enemy);
    }
}

void enemies_clear(game_t *game)
{
    memset(game->enemies, 0, sizeof(game->enemies));
}

void enemies_update(game_t *game, float dt)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (game->enemies[i].active) {
            update_enemy(game, &game->enemies[i], dt);
        }
    }
}

void enemies_animate(game_t *game, float dt)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        const enemy_t *enemy = &game->enemies[i];

        if (enemy->active && enemy->frozen <= 0.0f) {
            emit_trail(game, enemy, dt);
        }
    }
}

int enemies_count(const game_t *game)
{
    int count = 0;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (game->enemies[i].active) {
            count++;
        }
    }
    return count;
}

const enemy_t *enemies_find_boss(const game_t *game)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        const enemy_t *enemy = &game->enemies[i];

        if (enemy->active && enemy->type == ENEMY_BOSS) {
            return enemy;
        }
    }
    return NULL;
}

float enemy_opacity(const enemy_t *enemy)
{
    float wave = 0.5f + 0.9f * sinf(enemy->age * CLOAK_RATE + enemy->phase);

    if (enemy->type != ENEMY_CLOAKER) {
        return 1.0f;
    }
    return math_clamp(wave, CLOAK_MIN_OPACITY, 1.0f);
}

bool enemy_is_shielded(const enemy_t *enemy)
{
    if (enemy->type == ENEMY_BOSS) {
        return boss_deflects(enemy);
    }
    return enemy->type == ENEMY_SHIELDED && enemy->counter > 0;
}

bool enemy_contains(const enemy_t *enemy, sfVector2f point, float margin)
{
    const enemy_info_t *info = enemy_info(enemy->type);
    float radius_x = info->radius + margin;
    float radius_y = info->radius * info->aspect + margin;
    float dx = (point.x - enemy->position.x) / radius_x;
    float dy = (point.y - enemy->position.y) / radius_y;

    return dx * dx + dy * dy <= 1.0f;
}

/* Type-specific consequences of a kill. */
static void apply_death_effect(game_t *game, const enemy_t *enemy)
{
    switch (enemy->type) {
    case ENEMY_SPLITTER:
        enemy_spawn_minis(game, enemy->position);
        break;
    case ENEMY_ABDUCTOR:
        if (target_release(game, enemy->pumpkin)) {
            game_play_sound(game, SFX_PUMPKIN_SAVED, 1.0f);
            player_add_score(
                game, ABDUCT_SAVE_SCORE,
                vec2(enemy->position.x, enemy->position.y + 50.0f));
            player_note_rescue(game);
        }
        break;
    case ENEMY_GOLD:
        achievement_unlock(game, ACH_GOLD_RUSH);
        break;
    case ENEMY_BOSS:
        boss_destroy(game, enemy);
        break;
    default:
        break;
    }
}

static bool should_drop_pickup(game_t *game, const enemy_t *enemy)
{
    if (enemy->type == ENEMY_GOLD || enemy->type == ENEMY_BOSS) {
        return true;
    }
    if (enemy->type == ENEMY_MINI || enemy->type == ENEMY_BOMB) {
        return false;
    }
    return rng_chance(&game->rng, player_drop_chance(&game->player));
}

/*
 * Enemies born during the current frame (age 0) cannot be hit yet, so the
 * minis released by a kill never die from the shot that freed them.
 */
static bool is_targetable(const enemy_t *enemy)
{
    if (enemy->type == ENEMY_BOSS && boss_is_hidden(enemy)) {
        return false;
    }
    return enemy->active && enemy->age > 0.0f;
}

/* Friendly balloons and decoys are not worth a hit. */
static bool is_hostile(const enemy_t *enemy)
{
    return enemy->type != ENEMY_BALLOON && enemy->type != ENEMY_DECOY;
}

/*
 * A saucer destroyed while frozen bursts into ice shards that hurt its
 * neighbours; frozen ones take double damage, so a frozen pack goes off
 * like a string of firecrackers.
 */
static void shatter(game_t *game, const enemy_t *dead)
{
    static const sfColor ice = {170, 220, 255, 255};
    const burst_t shards = {18, 340, 6, 0.5f, 240, ice};

    fx_ring(&game->fx, dead->position, SHATTER_RADIUS, ice);
    fx_burst(&game->fx, dead->position, shards);
    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *other = &game->enemies[i];

        if (is_targetable(other) && is_hostile(other) &&
            enemy_contains(other, dead->position, SHATTER_RADIUS)) {
            enemy_damage(game, other, SHATTER_DAMAGE);
        }
    }
}

/* Freezes time for a beat; longer for the last saucer of a wave. */
static void apply_kill_hitstop(game_t *game)
{
    bool final = (game->wave.to_spawn <= 0 && enemies_count(game) == 0);
    float hitstop = final ? FINAL_KILL_HITSTOP : KILL_HITSTOP;

    if (hitstop > game->hitstop) {
        game->hitstop = hitstop;
    }
    fx_punch(&game->fx, final ? 1.0f : 0.35f);
}

static void kill_enemy(game_t *game, enemy_t *enemy)
{
    const enemy_info_t *info = enemy_info(enemy->type);
    enemy_t dead = *enemy; /* The slot may be reused by spawned minis. */

    enemy->active = false;
    if (dead.type == ENEMY_BALLOON) {
        player_penalize(game, dead.position);
        return;
    }
    if (dead.type == ENEMY_DECOY) {
        boss_pop_decoy(game, &dead);
        return;
    }
    player_reward(game, info->score, info->scrap, dead.position);
    fx_explosion(&game->fx, dead.position, info->radius, info->hull);
    fx_shake(&game->fx, 0.1f + info->radius * 0.004f);
    game_play_sound(game, SFX_EXPLODE, 36.0f / (info->radius + 6.0f));
    if (dead.type != ENEMY_BOMB && dead.type != ENEMY_BOSS) {
        fx_wreck(&game->fx, dead.position,
                 vec2(dead.velocity.x * 0.5f, WRECK_LAUNCH),
                 info->radius * 0.8f, info->hull);
    }
    apply_death_effect(game, &dead);
    if (dead.frozen > 0.0f) {
        shatter(game, &dead);
    }
    if (should_drop_pickup(game, &dead)) {
        pickups_spawn(game, dead.position);
    }
    apply_kill_hitstop(game);
}

/* The shot bounces off; a saucer's shield then needs time to recharge. */
static void deflect(game_t *game, enemy_t *enemy)
{
    float reach = enemy_info(enemy->type)->radius + 32.0f;

    if (enemy->type == ENEMY_SHIELDED) {
        enemy->counter = 0;
        enemy->timer = SHIELD_RECHARGE;
    }
    game_play_sound(game, SFX_SHIELD, 1.0f);
    fx_ring(&game->fx, enemy->position, reach,
            enemy_info(ENEMY_SHIELDED)->dome);
}

void enemy_damage(game_t *game, enemy_t *enemy, int amount)
{
    static const burst_t sparks = {8, 260, 6, 0.35f, 300, {255, 230, 150, 255}};

    enemy->hit_flash = 1.0f;
    if (enemy_is_shielded(enemy)) {
        deflect(game, enemy);
        return;
    }
    if (enemy->frozen > 0.0f) {
        amount *= FROZEN_DAMAGE_SCALE;
    }
    enemy->hp -= amount;
    if (enemy->type == ENEMY_BOSS) {
        boss_note_damage(enemy, amount);
    }
    if (enemy->hp > 0) {
        game_play_sound(game, SFX_HIT, 1.0f);
        fx_burst(&game->fx, enemy->position, sparks);
        return;
    }
    kill_enemy(game, enemy);
}

bool enemy_is_threat(const enemy_t *enemy)
{
    return is_targetable(enemy) && is_hostile(enemy) &&
           enemy->position.x > 0.0f && enemy->position.x < SCREEN_W &&
           enemy->position.y > 0.0f;
}

int enemies_shoot(game_t *game, sfVector2f point, float margin, int damage)
{
    int hostile_hits = 0;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *enemy = &game->enemies[i];

        if (!is_targetable(enemy) || !enemy_contains(enemy, point, margin)) {
            continue;
        }
        if (is_hostile(enemy)) {
            hostile_hits++;
        }
        enemy_damage(game, enemy, damage);
    }
    return hostile_hits;
}

void enemies_damage_all(game_t *game, int damage)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *enemy = &game->enemies[i];

        if (is_targetable(enemy) && is_hostile(enemy)) {
            enemy_damage(game, enemy, damage);
        }
    }
}

/* Distance from `point` to the segment [from, to]. */
static float distance_to_segment(sfVector2f point, sfVector2f from,
                                 sfVector2f to)
{
    float dx = to.x - from.x;
    float dy = to.y - from.y;
    float length_squared = dx * dx + dy * dy + 1e-6f;
    float along =
        ((point.x - from.x) * dx + (point.y - from.y) * dy) / length_squared;
    float t = math_clamp(along, 0.0f, 1.0f);

    return hypotf(point.x - (from.x + dx * t), point.y - (from.y + dy * t));
}

int enemies_shoot_line(game_t *game, sfVector2f from, sfVector2f to,
                       float width, int damage)
{
    int hostile_hits = 0;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *enemy = &game->enemies[i];
        const enemy_info_t *info = enemy_info(enemy->type);
        float reach = info->radius * (1.0f + info->aspect) * 0.5f + width;

        if (!is_targetable(enemy) ||
            distance_to_segment(enemy->position, from, to) > reach) {
            continue;
        }
        if (is_hostile(enemy)) {
            hostile_hits++;
        }
        enemy_damage(game, enemy, damage);
    }
    return hostile_hits;
}

int enemies_freeze(game_t *game, sfVector2f point, float radius, float seconds)
{
    int frozen = 0;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *enemy = &game->enemies[i];
        bool boss = (enemy->type == ENEMY_BOSS);

        if (!is_targetable(enemy) || !is_hostile(enemy) ||
            !enemy_contains(enemy, point, radius)) {
            continue;
        }
        enemy->frozen = boss ? seconds * BOSS_FREEZE_SCALE : seconds;
        enemy->hit_flash = 1.0f;
        frozen++;
    }
    return frozen;
}
