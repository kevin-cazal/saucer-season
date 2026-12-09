/*
 * snapshot.c - Network image of a co-op game, sent by the host each frame.
 */
#include "snapshot.h"

#include "boss.h"
#include "game.h"
#include "shop.h"

#include <string.h>

#define MAX_COUNTER   1000000000 /* Sanity bound for scores and counters. */
#define MAX_LEVEL     1000
#define MAX_HP        10000
#define MAX_PARTICLES 128 /* Largest burst accepted from the network. */

/* Everything of game_t that a snapshot carries. */
typedef struct {
    game_state_t state;
    mode_id_t mode;
    theme_id_t theme;
    float state_time;
    float time_left;
    bool new_record;
    wave_t wave;
    player_t player;
    seat_t host;
    seat_t guest;
    field_t field;
    gadgets_t gadgets;
    enemy_t enemies[MAX_ENEMIES];
    pickup_t pickups[MAX_PICKUPS];
    fx_log_t log;
} world_t;

/* Syncs an enum stored in `field`, valid from 0 to `count` - 1. */
#define SYNC_ENUM(buffer, field, count)                                        \
    do {                                                                       \
        int as_int = (int)(field);                                             \
        sync_int((buffer), &as_int, 0, (int)(count) - 1);                      \
        (field) = as_int;                                                      \
    } while (0)

void snapshot_sync_input(netbuf_t *buffer, input_t *input)
{
    int actions = (int)input->actions;

    sync_vector(buffer, &input->mouse);
    sync_bool(buffer, &input->trigger);
    sync_int(buffer, &actions, 0, (int)INPUT_ALL);
    input->actions = (unsigned)actions;
    input->mouse.x = math_clamp(input->mouse.x, 0.0f, SCREEN_W);
    input->mouse.y = math_clamp(input->mouse.y, 0.0f, SCREEN_H);
}

static void sync_arsenal(netbuf_t *buffer, arsenal_t *arsenal)
{
    SYNC_ENUM(buffer, arsenal->held, WEAPON_COUNT);
    sync_int(buffer, &arsenal->stacked, 0, WEAPON_STACK_MAX);
    sync_int(buffer, &arsenal->cycled, 0, WEAPON_STACK_MAX);
    for (int i = 0; i < WEAPON_STACK_MAX; i++) {
        SYNC_ENUM(buffer, arsenal->stack[i].id, WEAPON_COUNT);
        sync_int(buffer, &arsenal->stack[i].ammo, 0, MAX_LEVEL);
        sync_int(buffer, &arsenal->stack[i].spare, 0, MAX_COUNTER);
    }
    sync_bool(buffer, &arsenal->selected);
    sync_int(buffer, &arsenal->ammo, 0, MAX_LEVEL);
    sync_int(buffer, &arsenal->spare, 0, MAX_COUNTER);
    sync_float(buffer, &arsenal->cooldown);
    sync_float(buffer, &arsenal->reload_timer);
    sync_float(buffer, &arsenal->beam);
    sync_vector(buffer, &arsenal->beam_end);
    for (int i = 0; i < MAX_ROCKETS; i++) {
        sync_bool(buffer, &arsenal->rockets[i].active);
        sync_vector(buffer, &arsenal->rockets[i].position);
        sync_vector(buffer, &arsenal->rockets[i].target);
    }
}

static void sync_seat(netbuf_t *buffer, seat_t *seat)
{
    sync_vector(buffer, &seat->mouse);
    sync_int(buffer, &seat->shop_page, 0, SHOP_PAGE_COUNT - 1);
    sync_int(buffer, &seat->ammo, 0, MAX_LEVEL);
    sync_float(buffer, &seat->reload_timer);
    sync_float(buffer, &seat->recoil);
    sync_float(buffer, &seat->hit_marker);
    sync_arsenal(buffer, &seat->arsenal);
}

/* The shared part of the player; the guns travel in the seats. */
static void sync_player(netbuf_t *buffer, player_t *player)
{
    int *const counters[] = {
        &player->score,      &player->scrap,     &player->combo,
        &player->best_combo, &player->shots,     &player->hits,
        &player->kills,      &player->rescues,   &player->wave_shots,
        &player->wave_hits,  &player->guard_left};

    for (size_t i = 0; i < sizeof(counters) / sizeof(counters[0]); i++) {
        sync_int(buffer, counters[i], 0, MAX_COUNTER);
    }
    sync_float(buffer, &player->thunder);
    sync_float(buffer, &player->score_pulse);
    sync_float(buffer, &player->shown_score);
    for (int i = 0; i < PICKUP_TYPE_COUNT; i++) {
        sync_float(buffer, &player->effects[i]);
    }
    for (int i = 0; i < UPGRADE_COUNT; i++) {
        sync_int(buffer, &player->upgrades[i], 0, MAX_LEVEL);
    }
    sync_bool(buffer, &player->licensed);
}

static void sync_wave(netbuf_t *buffer, wave_t *wave)
{
    sync_int(buffer, &wave->number, 1, MAX_COUNTER);
    sync_int(buffer, &wave->to_spawn, 0, MAX_COUNTER);
    sync_float(buffer, &wave->spawn_timer);
    sync_float(buffer, &wave->intro_timer);
    sync_float(buffer, &wave->speed_scale);
    sync_bool(buffer, &wave->boss);
    sync_int(buffer, &wave->bonus_score, 0, MAX_COUNTER);
    sync_bool(buffer, &wave->sharpshooter);
}

static void sync_field(netbuf_t *buffer, field_t *field)
{
    sync_int(buffer, &field->count, 1, MAX_PUMPKINS);
    for (int i = 0; i < MAX_PUMPKINS; i++) {
        pumpkin_t *pumpkin = &field->pumpkins[i];

        SYNC_ENUM(buffer, pumpkin->state, PUMPKIN_LOST + 1);
        sync_vector(buffer, &pumpkin->position);
        sync_vector(buffer, &pumpkin->home);
        sync_float(buffer, &pumpkin->fall_speed);
        sync_float(buffer, &pumpkin->squash);
        sync_float(buffer, &pumpkin->hop);
        sync_bool(buffer, &pumpkin->claimed);
    }
}

static void sync_gadgets(netbuf_t *buffer, gadgets_t *gadgets)
{
    for (int i = 0; i < MAX_TURRETS; i++) {
        turret_t *turret = &gadgets->turrets[i];

        SYNC_ENUM(buffer, turret->state, TURRET_STATE_COUNT);
        sync_vector(buffer, &turret->position);
        sync_float(buffer, &turret->fall_speed);
        sync_float(buffer, &turret->cooldown);
        sync_float(buffer, &turret->age);
        sync_float(buffer, &turret->flash);
        sync_vector(buffer, &turret->shot);
        sync_int(buffer, &turret->rounds, 0, MAX_LEVEL);
        sync_bool(buffer, &turret->claimed);
        sync_bool(buffer, &turret->dropped);
    }
    for (int i = 0; i < MAX_DRONES; i++) {
        drone_t *drone = &gadgets->drones[i];

        SYNC_ENUM(buffer, drone->state, DRONE_STATE_COUNT);
        sync_vector(buffer, &drone->position);
        sync_vector(buffer, &drone->home);
        sync_float(buffer, &drone->age);
    }
}

static void sync_enemy(netbuf_t *buffer, enemy_t *enemy)
{
    float *const numbers[] = {&enemy->anchor, &enemy->phase,     &enemy->age,
                              &enemy->timer,  &enemy->hit_flash, &enemy->frozen,
                              &enemy->aux};

    SYNC_ENUM(buffer, enemy->type, ENEMY_TYPE_COUNT);
    sync_vector(buffer, &enemy->position);
    sync_vector(buffer, &enemy->velocity);
    for (size_t i = 0; i < sizeof(numbers) / sizeof(numbers[0]); i++) {
        sync_float(buffer, numbers[i]);
    }
    sync_int(buffer, &enemy->state, 0, MAX_LEVEL);
    sync_int(buffer, &enemy->step, 0, MAX_LEVEL);
    sync_int(buffer, &enemy->variant, 0, BOSS_KIND_COUNT - 1);
    sync_int(buffer, &enemy->counter, 0, MAX_COUNTER);
    sync_int(buffer, &enemy->hp, 0, MAX_HP);
    sync_int(buffer, &enemy->max_hp, 1, MAX_HP);
    sync_int(buffer, &enemy->pumpkin, FIELD_NO_PUMPKIN, TARGET_MAX);
}

static void sync_pickup(netbuf_t *buffer, pickup_t *pickup)
{
    SYNC_ENUM(buffer, pickup->type, PICKUP_TYPE_COUNT);
    SYNC_ENUM(buffer, pickup->weapon, WEAPON_COUNT);
    sync_vector(buffer, &pickup->position);
    sync_float(buffer, &pickup->anchor_x);
    sync_float(buffer, &pickup->age);
}

/* Syncs the active entries of a pool as (slot, entry) pairs. */
static void sync_enemies(netbuf_t *buffer, enemy_t *enemies)
{
    int count = 0;

    for (int i = 0; buffer->writing && i < MAX_ENEMIES; i++) {
        count += enemies[i].active ? 1 : 0;
    }
    sync_int(buffer, &count, 0, MAX_ENEMIES);
    for (int i = 0, done = 0; done < count && i < MAX_ENEMIES; i++) {
        int slot = i;

        if (buffer->writing && !enemies[i].active) {
            continue;
        }
        sync_int(buffer, &slot, 0, MAX_ENEMIES - 1);
        sync_enemy(buffer, &enemies[slot]);
        enemies[slot].active = true;
        done++;
    }
}

static void sync_pickups(netbuf_t *buffer, pickup_t *pickups)
{
    int count = 0;

    for (int i = 0; buffer->writing && i < MAX_PICKUPS; i++) {
        count += pickups[i].active ? 1 : 0;
    }
    sync_int(buffer, &count, 0, MAX_PICKUPS);
    for (int i = 0, done = 0; done < count && i < MAX_PICKUPS; i++) {
        int slot = i;

        if (buffer->writing && !pickups[i].active) {
            continue;
        }
        sync_int(buffer, &slot, 0, MAX_PICKUPS - 1);
        sync_pickup(buffer, &pickups[slot]);
        pickups[slot].active = true;
        done++;
    }
}

static void sync_event(netbuf_t *buffer, fx_event_t *event)
{
    bool worded = false;

    SYNC_ENUM(buffer, event->kind, FX_EVENT_KIND_COUNT);
    worded = (event->kind == FX_EVENT_POPUP || event->kind == FX_EVENT_CALLOUT);
    for (int i = 0; i < FX_EVENT_VALUES; i++) {
        sync_float(buffer, &event->values[i]);
    }
    if (event->kind == FX_EVENT_SOUND) {
        sync_int(buffer, &event->number, 0, SFX_COUNT - 1);
    } else {
        sync_int(buffer, &event->number, 0, MAX_PARTICLES);
    }
    sync_color(buffer, &event->color);
    if (worded) {
        sync_text(buffer, event->text, sizeof(event->text));
    }
}

static void sync_world(netbuf_t *buffer, world_t *world)
{
    int state = (int)world->state;

    sync_int(buffer, &state, STATE_PLAYING, STATE_GAME_OVER);
    world->state = (game_state_t)state;
    SYNC_ENUM(buffer, world->mode, MODE_COUNT);
    SYNC_ENUM(buffer, world->theme, THEME_COUNT);
    sync_float(buffer, &world->state_time);
    sync_float(buffer, &world->time_left);
    sync_bool(buffer, &world->new_record);
    sync_wave(buffer, &world->wave);
    sync_player(buffer, &world->player);
    sync_seat(buffer, &world->host);
    sync_seat(buffer, &world->guest);
    sync_field(buffer, &world->field);
    sync_gadgets(buffer, &world->gadgets);
    sync_enemies(buffer, world->enemies);
    sync_pickups(buffer, world->pickups);
    sync_int(buffer, &world->log.count, 0, FX_MAX_EVENTS);
    for (int i = 0; i < world->log.count; i++) {
        sync_event(buffer, &world->log.events[i]);
    }
}

/* Copies the player's own gun out of / into the game. */
static seat_t local_seat(const game_t *game)
{
    const player_t *player = &game->player;
    seat_t seat = {game->mouse,          game->shop_page, player->ammo,
                   player->reload_timer, player->recoil,  player->hit_marker,
                   game->arsenal};

    return seat;
}

void snapshot_write(game_t *game, netbuf_t *buffer)
{
    world_t world;

    world.state = game->state;
    world.mode = game->mode;
    world.theme = game->scene.theme;
    world.state_time = game->state_time;
    world.time_left = game->time_left;
    world.new_record = game->new_record;
    world.wave = game->wave;
    world.player = game->player;
    world.host = local_seat(game);
    world.guest = game->partner;
    world.field = game->field;
    world.gadgets = game->gadgets;
    memcpy(world.enemies, game->enemies, sizeof(world.enemies));
    memcpy(world.pickups, game->pickups, sizeof(world.pickups));
    world.log = game->fx.log;
    sync_world(buffer, &world);
    game->fx.log.count = 0;
}

/* Plays back the effects and sounds recorded on the host. */
static void replay_events(game_t *game, const fx_log_t *log)
{
    for (int i = 0; i < log->count; i++) {
        const fx_event_t *event = &log->events[i];

        if (event->kind == FX_EVENT_SOUND) {
            audio_play(game->audio, (sfx_id_t)event->number, event->values[0]);
        } else {
            fx_replay(&game->fx, event);
        }
    }
}

/* Installs a validated world; the guest keeps its own mouse position. */
static void apply_world(game_t *game, const world_t *world)
{
    player_t *player = &game->player;

    if (world->theme != game->scene.theme) {
        scene_set_theme(&game->scene, world->theme);
    }
    game->state = world->state;
    game->mode = world->mode;
    game->state_time = world->state_time;
    game->time_left = world->time_left;
    game->new_record = world->new_record;
    game->wave = world->wave;
    *player = world->player;
    player->ammo = world->guest.ammo;
    player->reload_timer = world->guest.reload_timer;
    player->recoil = world->guest.recoil;
    player->hit_marker = world->guest.hit_marker;
    game->shop_page = world->guest.shop_page;
    game->arsenal = world->guest.arsenal;
    game->partner = world->host;
    game->field = world->field;
    game->gadgets = world->gadgets;
    memcpy(game->enemies, world->enemies, sizeof(game->enemies));
    memcpy(game->pickups, world->pickups, sizeof(game->pickups));
    audio_play_music(game->audio,
                     (world->wave.boss && world->state == STATE_PLAYING)
                         ? MUSIC_BOSS
                         : MUSIC_CALM);
    replay_events(game, &world->log);
}

bool snapshot_read(game_t *game, netbuf_t *buffer)
{
    world_t world;

    memset(&world, 0, sizeof(world));
    sync_world(buffer, &world);
    if (buffer->failed || buffer->used != buffer->size) {
        return false;
    }
    apply_world(game, &world);
    return true;
}
