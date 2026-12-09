/*
 * boss.c - Boss saucers: four kinds, each with its own fight mechanic.
 */
#include "boss.h"

#include "achievement.h"
#include "game.h"

#include <math.h>
#include <stdio.h>

#define ENTRY_Y            (-160.0f)
#define FIGHT_Y            170.0f
#define ENTRY_SPEED        90.0f
#define HP_PER_TIER        25
#define RAGE_PACE          1.6f /* Time flows faster for an enraged boss. */
#define BOB_RATE           1.3f
#define BOB_HEIGHT         30.0f
#define ATTACK_DELAY       3.4f
#define ATTACK_MIN_DELAY   1.6f
#define ABDUCT_PERIOD      3 /* Every third Mothership launch abducts. */
#define BOMB_TIER          2 /* The Mothership drops bombs from this tier. */
#define WARDEN_GENERATORS  3
#define WARDEN_EXPOSED_FOR 6.5f
#define WARDEN_BOMB_DELAY  3.0f
#define ORBIT_RATE         1.5f
#define ORBIT_X            230.0f
#define ORBIT_Y            105.0f
#define PHANTOM_SHOW_TIME  4.2f
#define PHANTOM_FADE_TIME  0.5f
#define PHANTOM_GONE_TIME  0.7f
#define PHANTOM_LANES      3
#define PHANTOM_MIN_Y      130.0f
#define PHANTOM_MAX_Y      320.0f
#define PHANTOM_JITTER     50.0f
#define HIDDEN_OPACITY     0.35f
#define HARVEST_CRUISE_FOR 3.2f
#define HARVEST_SPEED      230.0f
#define HARVEST_MARGIN     170.0f
#define HARVEST_BEAM_TIME  5.0f
#define HARVEST_STUN_TIME  3.0f
#define HARVEST_HOLD       80.0f /* How far below the hull pumpkins end up. */
#define HARVEST_STAGGER    8     /* 1/8 of its health breaks the beam. */
#define HARVEST_SAVE_SCORE 600
#define TEXT_BUFFER        FX_CALLOUT_LENGTH
#define BOSS_RAID          3   /* Versus: raiders sent by a boss kill. */
#define COOP_HP_PERCENT    160 /* Two guns: bosses are tougher. */

static const boss_info_t BOSS_INFOS[BOSS_KIND_COUNT] = {
    [BOSS_MOTHERSHIP] = {"MOTHERSHIP",
                         "MOTHERSHIP INCOMING!",
                         100,
                         {110, 100, 140, 255},
                         {255, 90, 120, 255}},
    [BOSS_WARDEN] = {"THE WARDEN",
                     "THE WARDEN: BREAK ITS GENERATORS FIRST!",
                     70,
                     {70, 100, 150, 255},
                     {110, 220, 255, 255}},
    [BOSS_PHANTOM] = {"THE PHANTOM",
                      "THE PHANTOM: DECOYS FLICKER, IT DOES NOT!",
                      75,
                      {90, 70, 130, 255},
                      {200, 130, 255, 255}},
    [BOSS_HARVESTER] = {"THE HARVESTER",
                        "THE HARVESTER: SHOOT ITS CORE WHILE IT BEAMS!",
                        80,
                        {120, 110, 70, 255},
                        {140, 255, 150, 255}},
};

static const sfColor ALERT = {255, 70, 60, 255};
static const sfColor GOOD_NEWS = {140, 255, 160, 255};

const boss_info_t *boss_info(boss_kind_t kind)
{
    return &BOSS_INFOS[kind];
}

static int tier_of(const game_t *game)
{
    return game->wave.number / WAVE_BOSS_PERIOD;
}

boss_kind_t boss_kind_for_wave(int number)
{
    int tier = number / WAVE_BOSS_PERIOD;

    return (tier < 1) ? BOSS_MOTHERSHIP
                      : (boss_kind_t)((tier - 1) % BOSS_KIND_COUNT);
}

void boss_place(const game_t *game, enemy_t *boss)
{
    int tier = tier_of(game);
    boss_kind_t kind = boss_kind_for_wave(game->wave.number);
    int hp = boss->hp + HP_PER_TIER * (tier > 1 ? tier - 1 : 0);

    boss->variant = kind;
    boss->position = vec2(SCREEN_W * 0.5f, ENTRY_Y);
    boss->velocity = vec2(HARVEST_SPEED, 0.0f);
    boss->hp = hp * BOSS_INFOS[kind].hp_percent / 100;
    if (net_is_coop(game)) {
        boss->hp = boss->hp * COOP_HP_PERCENT / 100;
    }
    boss->max_hp = boss->hp;
    boss->timer = ATTACK_DELAY;
    boss->aux = PHANTOM_SHOW_TIME;
}

/* Announces "<BOSS NAME> <what>" in the middle of the screen. */
static void announce(game_t *game, const enemy_t *boss, const char *what,
                     sfColor color)
{
    char text[TEXT_BUFFER];

    snprintf(text, sizeof(text), "%s %s", BOSS_INFOS[boss->variant].name, what);
    fx_callout(&game->fx, text, color);
}

/* Slow figure-of-eight patrol around the middle of the sky. */
static void sweep(enemy_t *boss, float rate, float reach)
{
    float fight_time = boss->age - boss->anchor;

    boss->position.x = SCREEN_W * 0.5f + sinf(fight_time * rate) * reach;
    boss->position.y = FIGHT_Y + sinf(fight_time * BOB_RATE) * BOB_HEIGHT;
}

/* ------------------------------------------------------------ Mothership */

static void mothership_launch(game_t *game, enemy_t *boss)
{
    int tier = tier_of(game);
    float delay = ATTACK_DELAY - 0.3f * (float)tier;
    int turn = 0;

    boss->timer = (delay > ATTACK_MIN_DELAY) ? delay : ATTACK_MIN_DELAY;
    boss->counter++;
    turn = boss->counter % ABDUCT_PERIOD;
    if (turn == 0) {
        enemy_t *abductor = enemy_spawn(game, ENEMY_ABDUCTOR);

        if (abductor != NULL) {
            abductor->position = boss->position;
        }
    } else if (turn == 1 && tier >= BOMB_TIER) {
        enemy_drop_bomb(game, boss->position);
    } else {
        enemy_spawn_minis(game, boss->position);
    }
    fx_ring(&game->fx, boss->position, 160.0f,
            BOSS_INFOS[BOSS_MOTHERSHIP].dome);
}

static void update_mothership(game_t *game, enemy_t *boss, float pace)
{
    sweep(boss, 0.5f, 400.0f);
    boss->timer -= pace;
    if (boss->timer <= 0.0f) {
        mothership_launch(game, boss);
    }
}

/* ---------------------------------------------------------------- Warden */

static int count_generators(const game_t *game)
{
    int count = 0;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        const enemy_t *enemy = &game->enemies[i];

        if (enemy->active && enemy->type == ENEMY_GENERATOR) {
            count++;
        }
    }
    return count;
}

/* Deploys a ring of generators (one more when enraged): shield up. */
static void warden_deploy(game_t *game, enemy_t *boss)
{
    int count = WARDEN_GENERATORS + ((boss->state == BOSS_RAGE) ? 1 : 0);

    for (int i = 0; i < count; i++) {
        enemy_t *generator = enemy_spawn(game, ENEMY_GENERATOR);

        if (generator != NULL) {
            generator->phase = TAU_F * (float)i / (float)count;
            generator->position = boss->position;
        }
    }
    boss->step = WARDEN_SHIELDED;
    game_play_sound(game, SFX_SHIELD, 0.6f);
    fx_ring(&game->fx, boss->position, 260.0f, BOSS_INFOS[BOSS_WARDEN].dome);
}

static void update_warden(game_t *game, enemy_t *boss, float pace)
{
    sweep(boss, 0.3f, 300.0f);
    if (boss->step == WARDEN_CHARGING) {
        warden_deploy(game, boss);
    } else if (boss->step == WARDEN_SHIELDED) {
        if (count_generators(game) == 0) {
            boss->step = WARDEN_EXPOSED;
            boss->aux = WARDEN_EXPOSED_FOR;
            fx_callout(&game->fx, "SHIELD DOWN!", GOOD_NEWS);
            fx_flash(&game->fx, BOSS_INFOS[BOSS_WARDEN].dome, 0.35f);
            game_play_sound(game, SFX_BIG_EXPLODE, 1.6f);
        }
    } else {
        boss->aux -= pace;
        if (boss->aux <= 0.0f) {
            boss->step = WARDEN_CHARGING;
        }
    }
    boss->timer -= pace;
    if (boss->timer <= 0.0f) {
        boss->timer = WARDEN_BOMB_DELAY;
        enemy_drop_bomb(game, boss->position);
    }
}

void boss_update_generator(const game_t *game, enemy_t *generator)
{
    const enemy_t *boss = enemies_find_boss(game);
    float angle = generator->phase + generator->age * ORBIT_RATE;

    if (boss == NULL) {
        generator->active = false;
        return;
    }
    generator->position = vec2(boss->position.x + cosf(angle) * ORBIT_X,
                               boss->position.y + sinf(angle) * ORBIT_Y);
}

/* --------------------------------------------------------------- Phantom */

/* Reappears in a random lane and fills the other lanes with decoys. */
static void phantom_relocate(game_t *game, enemy_t *boss)
{
    int lanes = PHANTOM_LANES + ((boss->state == BOSS_RAGE) ? 1 : 0);
    int real = rng_int(&game->rng, 0, lanes - 1);

    for (int lane = 0; lane < lanes; lane++) {
        float x = SCREEN_W * ((float)lane + 0.5f) / (float)lanes +
                  rng_range(&game->rng, -PHANTOM_JITTER, PHANTOM_JITTER);
        float y = rng_range(&game->rng, PHANTOM_MIN_Y, PHANTOM_MAX_Y);
        enemy_t *decoy = NULL;

        if (lane == real) {
            boss->position = vec2(x, y);
            continue;
        }
        decoy = enemy_spawn(game, ENEMY_DECOY);
        if (decoy != NULL) {
            decoy->position = vec2(x, y);
        }
    }
    game_play_sound(game, SFX_HOVER, 0.5f);
}

static void phantom_strike(game_t *game, const enemy_t *boss)
{
    enemy_t *cloaker = enemy_spawn(game, ENEMY_CLOAKER);

    if (cloaker != NULL) {
        cloaker->position = boss->position;
        cloaker->anchor = boss->position.y;
    }
    fx_ring(&game->fx, boss->position, 140.0f, BOSS_INFOS[BOSS_PHANTOM].dome);
}

static void update_phantom(game_t *game, enemy_t *boss, float pace)
{
    boss->aux -= pace;
    if (boss->aux > 0.0f) {
        return;
    }
    switch (boss->step) {
    case PHANTOM_SHOWN:
        boss->step = PHANTOM_FADING;
        boss->aux = PHANTOM_FADE_TIME;
        break;
    case PHANTOM_FADING:
        boss->step = PHANTOM_GONE;
        boss->aux = PHANTOM_GONE_TIME;
        break;
    case PHANTOM_GONE:
        phantom_relocate(game, boss);
        boss->step = PHANTOM_APPEARING;
        boss->aux = PHANTOM_FADE_TIME;
        break;
    default:
        boss->step = PHANTOM_SHOWN;
        boss->aux = PHANTOM_SHOW_TIME;
        phantom_strike(game, boss);
        break;
    }
}

void boss_update_decoy(const game_t *game, enemy_t *decoy)
{
    const enemy_t *boss = enemies_find_boss(game);

    if (boss == NULL || boss->step == PHANTOM_GONE) {
        decoy->active = false;
    }
}

void boss_pop_decoy(game_t *game, const enemy_t *decoy)
{
    burst_t smoke = {30, 260, 9, 0.6f, 0, BOSS_INFOS[BOSS_PHANTOM].dome};

    fx_burst(&game->fx, decoy->position, smoke);
    fx_popup(&game->fx, vec2(decoy->position.x, decoy->position.y - 60.0f),
             "DECOY!", 3.5f, ALERT);
    game_play_sound(game, SFX_DENY, 1.2f);
    enemy_spawn_minis(game, decoy->position);
}

/* ------------------------------------------------------------- Harvester */

static void harvester_rest(enemy_t *boss, harvester_step_t step, float time)
{
    boss->step = step;
    boss->pumpkin = FIELD_NO_PUMPKIN;
    boss->timer = HARVEST_CRUISE_FOR;
    boss->aux = time;
}

/* Patrols, then picks a pumpkin and flies over it to open the beam. */
static void harvester_cruise(game_t *game, enemy_t *boss, float pace)
{
    float bob = sinf((boss->age - boss->anchor) * BOB_RATE) * BOB_HEIGHT;

    boss->position.y = FIGHT_Y + bob;
    if (boss->pumpkin != FIELD_NO_PUMPKIN) {
        float home_x = target_home(game, boss->pumpkin).x;

        boss->position.x =
            math_approach(boss->position.x, home_x, HARVEST_SPEED * pace);
        if (boss->position.x == home_x) {
            boss->step = HARVESTER_BEAM;
            boss->aux = HARVEST_BEAM_TIME;
            boss->counter = 0;
            fx_callout(&game->fx, "SHOOT THE CORE!", ALERT);
            game_play_sound(game, SFX_ALARM, 1.0f);
        }
        return;
    }
    boss->position.x += boss->velocity.x * pace;
    if ((boss->position.x > SCREEN_W - HARVEST_MARGIN &&
         boss->velocity.x > 0.0f) ||
        (boss->position.x < HARVEST_MARGIN && boss->velocity.x < 0.0f)) {
        boss->velocity.x = -boss->velocity.x;
    }
    boss->timer -= pace;
    if (boss->timer > 0.0f) {
        return;
    }
    boss->pumpkin = target_claim(game);
    if (boss->pumpkin == FIELD_NO_PUMPKIN) {
        harvester_rest(boss, HARVESTER_STUNNED, HARVEST_STUN_TIME);
    }
}

/* The beam was broken in time: the pumpkin drops back, the boss reels. */
static void harvester_stagger(game_t *game, enemy_t *boss)
{
    if (target_release(game, boss->pumpkin)) {
        game_play_sound(game, SFX_PUMPKIN_SAVED, 1.0f);
        player_add_score(game, HARVEST_SAVE_SCORE,
                         vec2(boss->position.x, boss->position.y + 90.0f));
        player_note_rescue(game);
    }
    harvester_rest(boss, HARVESTER_STUNNED, HARVEST_STUN_TIME);
    fx_callout(&game->fx, "BEAM BROKEN!", GOOD_NEWS);
    fx_flash(&game->fx, sfWhite, 0.3f);
    fx_shake(&game->fx, 0.6f);
    game_play_sound(game, SFX_BIG_EXPLODE, 1.5f);
}

static void harvester_beam(game_t *game, enemy_t *boss, float pace)
{
    sfVector2f home = target_home(game, boss->pumpkin);
    float progress = 0.0f;

    boss->aux -= pace * target_fragility(boss->pumpkin);
    progress = math_clamp(1.0f - boss->aux / HARVEST_BEAM_TIME, 0.0f, 1.0f);
    target_carry(game, boss->pumpkin,
                 math_lerp(home.y, boss->position.y + HARVEST_HOLD,
                           progress * progress));
    if (boss->counter * HARVEST_STAGGER >= boss->max_hp) {
        harvester_stagger(game, boss);
    } else if (boss->aux <= 0.0f) {
        if (target_lose(game, boss->pumpkin)) {
            player_lose_pumpkin(game, home, "PUMPKIN HARVESTED!");
        }
        harvester_rest(boss, HARVESTER_CRUISE, 0.0f);
        if (boss->state == BOSS_RAGE) {
            enemy_drop_bomb(game, boss->position);
        }
    }
}

static void update_harvester(game_t *game, enemy_t *boss, float pace)
{
    if (boss->step == HARVESTER_CRUISE) {
        harvester_cruise(game, boss, pace);
    } else if (boss->step == HARVESTER_BEAM) {
        harvester_beam(game, boss, pace);
    } else {
        boss->aux -= pace;
        if (boss->aux <= 0.0f) {
            boss->step = HARVESTER_CRUISE;
        }
    }
}

/* ---------------------------------------------------------------- Common */

void boss_update(game_t *game, enemy_t *boss, float dt)
{
    static void (*const behaviors[BOSS_KIND_COUNT])(game_t *, enemy_t *,
                                                    float) = {
        [BOSS_MOTHERSHIP] = update_mothership,
        [BOSS_WARDEN] = update_warden,
        [BOSS_PHANTOM] = update_phantom,
        [BOSS_HARVESTER] = update_harvester,
    };

    if (boss->state == BOSS_ENTER) {
        boss->position.y =
            math_approach(boss->position.y, FIGHT_Y, ENTRY_SPEED * dt);
        if (boss->position.y == FIGHT_Y) {
            boss->state = BOSS_FIGHT;
            boss->anchor = boss->age;
        }
        return;
    }
    if (boss->state == BOSS_FIGHT && boss->hp * 2 < boss->max_hp) {
        boss->state = BOSS_RAGE;
        announce(game, boss, "ENRAGED!", ALERT);
        fx_flash(&game->fx, sfRed, 0.3f);
        game_play_sound(game, SFX_ALARM, 0.7f);
    }
    behaviors[boss->variant](game, boss,
                             (boss->state == BOSS_RAGE) ? dt * RAGE_PACE : dt);
}

bool boss_deflects(const enemy_t *boss)
{
    if (boss->variant == BOSS_WARDEN) {
        return boss->step != WARDEN_EXPOSED;
    }
    return boss->variant == BOSS_HARVESTER && boss->step == HARVESTER_CRUISE;
}

/* Visibility of the Phantom itself along its vanishing act. */
static float phantom_opacity(const enemy_t *boss)
{
    float fade = math_clamp(boss->aux / PHANTOM_FADE_TIME, 0.0f, 1.0f);

    if (boss->variant != BOSS_PHANTOM || boss->step == PHANTOM_SHOWN) {
        return 1.0f;
    }
    if (boss->step == PHANTOM_GONE) {
        return 0.0f;
    }
    return (boss->step == PHANTOM_FADING) ? fade : 1.0f - fade;
}

bool boss_is_hidden(const enemy_t *boss)
{
    return phantom_opacity(boss) < HIDDEN_OPACITY;
}

float boss_opacity(const game_t *game, const enemy_t *enemy)
{
    const enemy_t *boss = enemies_find_boss(game);
    float flicker = 0.62f + 0.2f * sinf(enemy->age * 23.0f + enemy->phase);

    if (enemy->type == ENEMY_BOSS) {
        return phantom_opacity(enemy);
    }
    return (boss == NULL) ? 0.0f : flicker * phantom_opacity(boss);
}

void boss_note_damage(enemy_t *boss, int amount)
{
    if (boss->variant == BOSS_HARVESTER && boss->step == HARVESTER_BEAM) {
        boss->counter += amount;
    }
}

/* Blows up the generators and decoys that outlive their boss. */
static void clear_helpers(game_t *game)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *enemy = &game->enemies[i];

        if (!enemy->active ||
            (enemy->type != ENEMY_GENERATOR && enemy->type != ENEMY_DECOY)) {
            continue;
        }
        enemy->active = false;
        fx_explosion(&game->fx, enemy->position, 30.0f,
                     enemy_info(enemy->type)->dome);
    }
}

void boss_destroy(game_t *game, const enemy_t *boss)
{
    static const sfVector2f blasts[4] = {
        {-80.0f, -20.0f}, {70.0f, 10.0f}, {-20.0f, 30.0f}, {30.0f, -40.0f}};
    const boss_info_t *info = &BOSS_INFOS[boss->variant];
    float radius = enemy_info(ENEMY_BOSS)->radius;

    for (int i = 0; i < 4; i++) {
        sfVector2f position = vec2_add(boss->position, blasts[i]);

        fx_explosion(&game->fx, position, radius * 0.6f, info->dome);
        fx_wreck(&game->fx, position, vec2(blasts[i].x * 3.0f, -260.0f),
                 radius * 0.35f, info->hull);
    }
    if (boss->pumpkin != FIELD_NO_PUMPKIN &&
        target_release(game, boss->pumpkin)) {
        game_play_sound(game, SFX_PUMPKIN_SAVED, 1.0f);
        player_note_rescue(game);
    }
    clear_helpers(game);
    net_send_raid(game, BOSS_RAID);
    fx_flash(&game->fx, sfWhite, 0.8f);
    fx_shake(&game->fx, 1.0f);
    announce(game, boss, "DOWN!", sfYellow);
    game_play_sound(game, SFX_BIG_EXPLODE, 1.0f);
    game->save.total_bosses++;
    achievement_unlock(game, ACH_BOSS_SLAYER);
    wave_stop_spawning(game);
}

const char *boss_hint(const enemy_t *boss)
{
    if (boss->state == BOSS_ENTER) {
        return "";
    }
    switch (boss->variant) {
    case BOSS_WARDEN:
        return (boss->step == WARDEN_EXPOSED) ? "SHIELD DOWN - FIRE!"
                                              : "DESTROY THE GENERATORS";
    case BOSS_PHANTOM:
        return "DECOYS FLICKER";
    case BOSS_HARVESTER:
        if (boss->step == HARVESTER_CRUISE) {
            return "ARMORED - WAIT FOR ITS BEAM";
        }
        return (boss->step == HARVESTER_BEAM) ? "SHOOT THE CORE!"
                                              : "STUNNED - FIRE!";
    default:
        return "";
    }
}
