/*
 * player.c - The player's gun, score, combo, upgrades and active effects.
 */
#include "player.h"

#include "achievement.h"
#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define BASE_CLIP            6
#define CLIP_PER_LEVEL       2
#define BASE_RELOAD_TIME     1.0f
#define RELOAD_LEVEL_RATIO   0.8f
#define BASE_BLAST           5.0f
#define BLAST_PER_LEVEL      7.0f
#define MEGA_BLAST_BONUS     70.0f
#define BASE_DROP_CHANCE     0.06f
#define DROP_PER_LEVEL       0.04f
#define HITS_PER_MULTIPLIER  3
#define MAX_MULTIPLIER       8
#define RECOIL_RECOVERY      7.0f
#define MARKER_DECAY         5.0f
#define PULSE_DECAY          4.0f
#define SCORE_ROLL_RATE      10.0f
#define MULTI_HIT_BONUS      250
#define BALLOON_PENALTY      500
#define MUZZLE_RING          22.0f
#define POPUP_BUFFER         28
#define MAGNET_STEPS         4     /* Each magnet level adds 1/4 more scrap. */
#define THUNDER_KILLS        14.0f /* Kills needed for a full charge. */
#define CAPACITOR_BONUS      0.35f
#define THUNDER_TARGETS      6
#define THUNDER_DAMAGE       4
#define STORM_CALLER_KILLS   5
#define THUNDER_RAID_HITS    3 /* Versus: a big strike sends a raider. */
#define GUARDIAN_RESCUES     5
#define VETERAN_KILLS        1000
#define TYCOON_SCRAP         400
#define ON_FIRE_STREAK       30
#define RUSH_KILL_TIME       0.5f
#define RUSH_PUMPKIN_PENALTY 10.0f
#define STREAK_COUNT         4
#define CRIT_PER_LEVEL       0.12f
#define CRIT_SCALE           3
#define AUTOLOADER_PER_LEVEL 0.2f
#define ARC_PER_LEVEL        0.25f
#define ARC_DAMAGE           2
#define ARC_RANGE            340.0f
#define FRENZY_STEP          2
#define STORM_TARGETS        2
#define DYNAMO_PER_LEVEL     0.25f
#define FUSE_PER_LEVEL       0.25f
#define SAVINGS_PERCENT      10
#define SAVINGS_CAP          60 /* Most interest one level can pay per wave. */
#define SCARECROW_PER_LEVEL  0.15f

typedef struct {
    int hits;
    const char *text;
} streak_t;

static const streak_t STREAKS[STREAK_COUNT] = {
    {10, "ON FIRE!"},
    {20, "UNSTOPPABLE!"},
    {ON_FIRE_STREAK, "LEGENDARY!"},
    {50, "SAUCER SLAYER!"},
};

static const sfColor SCORE_COLOR = {255, 240, 150, 255};
static const sfColor COMBO_COLOR = {120, 255, 220, 255};
static const sfColor PENALTY_COLOR = {255, 90, 90, 255};
static const sfColor THUNDER_COLOR = {150, 210, 255, 255};
static const sfColor CRIT_COLOR = {255, 130, 60, 255};

void player_reset(player_t *player)
{
    memset(player, 0, sizeof(*player));
    player->ammo = BASE_CLIP;
}

void player_begin_wave(player_t *player)
{
    float head_start =
        DYNAMO_PER_LEVEL * (float)player->upgrades[UPGRADE_DYNAMO];

    player->wave_shots = 0;
    player->wave_hits = 0;
    player->guard_left = player->upgrades[UPGRADE_GUARD];
    if (player->thunder < head_start) {
        player->thunder = head_start;
    }
}

void player_update_gun(game_t *game, float dt)
{
    player_t *player = &game->player;

    player->recoil = math_approach(player->recoil, 0.0f, RECOIL_RECOVERY * dt);
    player->hit_marker =
        math_approach(player->hit_marker, 0.0f, MARKER_DECAY * dt);
    if (player->reload_timer > 0.0f) {
        player->reload_timer -= dt;
        if (player->reload_timer <= 0.0f) {
            player->reload_timer = 0.0f;
            player->ammo = player_clip_size(player);
        }
    }
}

void player_update(game_t *game, float dt)
{
    player_t *player = &game->player;
    float gap = (float)player->score - player->shown_score;
    float roll = math_clamp(SCORE_ROLL_RATE * dt, 0.0f, 1.0f);

    player->score_pulse =
        math_approach(player->score_pulse, 0.0f, PULSE_DECAY * dt);
    player->shown_score = (fabsf(gap) < 1.0f)
                              ? (float)player->score
                              : player->shown_score + gap * roll;
    for (int i = 0; i < PICKUP_TYPE_COUNT; i++) {
        player->effects[i] = math_approach(player->effects[i], 0.0f, dt);
    }
    player_update_gun(game, dt);
}

void player_reload(game_t *game)
{
    player_t *player = &game->player;

    if (player->reload_timer > 0.0f ||
        player->ammo >= player_clip_size(player)) {
        return;
    }
    player->reload_timer = player_reload_time(player);
    game_play_sound(game, SFX_RELOAD, 1.0f);
}

/* Announces the hit-streak milestones crossed between two combo values. */
static void announce_streak(game_t *game, int before, int after)
{
    for (int i = 0; i < STREAK_COUNT; i++) {
        if (before < STREAKS[i].hits && after >= STREAKS[i].hits) {
            fx_callout(&game->fx, STREAKS[i].text, COMBO_COLOR);
            game_play_sound(game, SFX_CALLOUT, 1.0f + 0.15f * (float)i);
        }
    }
    if (after >= ON_FIRE_STREAK) {
        achievement_unlock(game, ACH_ON_FIRE);
    }
}

/* Extends the combo and celebrates each new multiplier level. */
static void extend_combo(game_t *game, int hits)
{
    player_t *player = &game->player;
    int before = player_multiplier(player);
    int after = 0;

    announce_streak(game, player->combo, player->combo + hits);
    player->combo += hits;
    if (player->combo > player->best_combo) {
        player->best_combo = player->combo;
    }
    after = player_multiplier(player);
    if (after > before) {
        char text[POPUP_BUFFER];

        snprintf(text, sizeof(text), "COMBO X%d", after);
        fx_popup(&game->fx, vec2(game->mouse.x, game->mouse.y - 70.0f), text,
                 3.0f, COMBO_COLOR);
        game_play_sound(game, SFX_COMBO, 0.9f + 0.1f * (float)after);
    }
    if (after >= MAX_MULTIPLIER) {
        achievement_unlock(game, ACH_COMBO_MASTER);
    }
}

/* Breaks the combo, unless a Combo Guard charge absorbs the miss. */
static void miss(game_t *game)
{
    player_t *player = &game->player;

    if (player->combo >= HITS_PER_MULTIPLIER && player->guard_left > 0) {
        player->guard_left--;
        fx_popup(&game->fx, vec2(game->mouse.x, game->mouse.y - 50.0f),
                 "COMBO GUARDED", 2.5f, COMBO_COLOR);
        return;
    }
    player->combo = 0;
}

static void celebrate_multi_hit(game_t *game, int hits)
{
    static const char *const names[] = {"DOUBLE KILL!", "TRIPLE KILL!",
                                        "MEGA KILL!"};
    player_t *player = &game->player;
    int rank = (hits > 4) ? 2 : hits - 2;

    player->score += MULTI_HIT_BONUS * hits * player_multiplier(player);
    fx_callout(&game->fx, names[rank], SCORE_COLOR);
    fx_flash(&game->fx, sfWhite, 0.15f);
    game_play_sound(game, SFX_CALLOUT, 1.0f + 0.2f * (float)rank);
    if (hits >= 3) {
        achievement_unlock(game, ACH_MULTI_KILL);
    }
}

/* Updates accuracy and combo once the shot's hits are known. */
static void resolve_shot(game_t *game, int hits)
{
    player_t *player = &game->player;

    if (hits == 0) {
        miss(game);
        return;
    }
    player->hits++;
    player->wave_hits++;
    player->hit_marker = 1.0f;
    extend_combo(game, hits);
    if (hits >= 2) {
        celebrate_multi_hit(game, hits);
    }
}

void player_note_shot(game_t *game, int hits, bool forgiving)
{
    if (hits == 0 && forgiving) {
        return;
    }
    game->player.shots++;
    game->player.wave_shots++;
    resolve_shot(game, hits);
}

static void fire_feedback(game_t *game)
{
    static const burst_t sparks = {6, 220, 5, 0.25f, 0, {255, 240, 200, 255}};
    static const burst_t casing = {1, 320, 9, 0.8f, 1100, {230, 180, 70, 255}};
    float radius = player_blast_radius(&game->player) + MUZZLE_RING;

    game->player.recoil = 1.0f;
    game_play_sound(game, SFX_SHOT, rng_range(&game->rng, 0.92f, 1.08f));
    fx_shake(&game->fx, 0.12f);
    fx_punch(&game->fx, 0.2f);
    fx_ring(&game->fx, game->mouse, radius, sfWhite);
    fx_burst(&game->fx, game->mouse, sparks);
    fx_burst(&game->fx, vec2(SCREEN_W - 70.0f, SCREEN_H - 70.0f), casing);
}

/* Rolls the per-level chance of a luck-based upgrade. */
static bool roll_upgrade(game_t *game, upgrade_t upgrade, float per_level)
{
    int level = game->player.upgrades[upgrade];

    return level > 0 && rng_chance(&game->rng, per_level * (float)level);
}

/* Closest hostile saucer within ARC_RANGE of `point`, or NULL. */
static enemy_t *nearest_threat(game_t *game, sfVector2f point)
{
    enemy_t *nearest = NULL;
    float best = ARC_RANGE * ARC_RANGE;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        enemy_t *enemy = &game->enemies[i];
        float dx = enemy->position.x - point.x;
        float dy = enemy->position.y - point.y;

        if (enemy_is_threat(enemy) && dx * dx + dy * dy < best) {
            best = dx * dx + dy * dy;
            nearest = enemy;
        }
    }
    return nearest;
}

/* Arc Rounds: each kill of the shot may zap the nearest saucer. */
static void arc_from_kills(game_t *game, int kills)
{
    for (int i = 0; i < kills; i++) {
        enemy_t *target = nearest_threat(game, game->mouse);

        if (target == NULL || !roll_upgrade(game, UPGRADE_ARC, ARC_PER_LEVEL)) {
            continue;
        }
        fx_bolt(&game->fx, game->mouse, target->position);
        enemy_damage(game, target, ARC_DAMAGE);
    }
}

/* Autoloader: a killing shot may put its shell back in the clip. */
static void refund_shell(game_t *game)
{
    player_t *player = &game->player;

    if (player->ammo >= player_clip_size(player) ||
        !roll_upgrade(game, UPGRADE_AUTOLOADER, AUTOLOADER_PER_LEVEL)) {
        return;
    }
    player->ammo++;
    game_play_sound(game, SFX_TICK, 1.4f);
    fx_popup(&game->fx, vec2(game->mouse.x, game->mouse.y + 50.0f),
             "SHELL BACK", 2.0f, COMBO_COLOR);
}

/* Applies the upgrades that trigger on the outcome of a shot. */
static void apply_shot_perks(game_t *game, int hits, int kills, bool crit)
{
    if (crit && hits > 0) {
        fx_popup(&game->fx, vec2(game->mouse.x, game->mouse.y - 100.0f),
                 "CRIT!", 3.5f, CRIT_COLOR);
        fx_shake(&game->fx, 0.25f);
        fx_punch(&game->fx, 0.4f);
    }
    if (kills > 0) {
        refund_shell(game);
        arc_from_kills(game, kills);
    }
}

void player_shoot(game_t *game)
{
    player_t *player = &game->player;
    bool endless = player_has_effect(player, PICKUP_AMMO);
    bool crit = false;
    float margin = player_blast_radius(player);
    int kills_before = player->kills;
    int hits = 0;

    if (weapon_is_selected(game)) {
        weapon_fire(game);
        return;
    }
    if (player->reload_timer > 0.0f && !endless) {
        return;
    }
    if (player->ammo <= 0 && !endless) {
        game_play_sound(game, SFX_EMPTY, 1.0f);
        player_reload(game);
        return;
    }
    if (!endless) {
        player->ammo--;
    }
    player->shots++;
    player->wave_shots++;
    fire_feedback(game);
    crit = roll_upgrade(game, UPGRADE_CRIT, CRIT_PER_LEVEL);
    hits = pickups_shoot(game, game->mouse, margin);
    hits += enemies_shoot(game, game->mouse, margin,
                          player_damage(player) * (crit ? CRIT_SCALE : 1));
    resolve_shot(game, hits);
    apply_shot_perks(game, hits, player->kills - kills_before, crit);
    if (player->ammo <= 0 && !endless) {
        player_reload(game);
    }
}

/* Strikes the threats on screen in a chain; returns how many were hit. */
static int strike_threats(game_t *game)
{
    int storm = game->player.upgrades[UPGRADE_STORM];
    int targets = THUNDER_TARGETS + STORM_TARGETS * storm;
    sfVector2f from = game->mouse;
    int struck = 0;

    for (int i = 0; i < MAX_ENEMIES && struck < targets; i++) {
        enemy_t *enemy = &game->enemies[i];

        if (!enemy_is_threat(enemy)) {
            continue;
        }
        fx_bolt(&game->fx, from, enemy->position);
        from = enemy->position;
        enemy_damage(game, enemy, THUNDER_DAMAGE + storm);
        struck++;
    }
    return struck;
}

void player_use_thunder(game_t *game)
{
    player_t *player = &game->player;
    int kills_before = player->kills;
    int struck = 0;

    if (player->thunder >= 1.0f) {
        struck = strike_threats(game);
    }
    if (struck == 0) {
        game_play_sound(game, SFX_EMPTY, 1.0f);
        return;
    }
    player->thunder = 0.0f;
    player->hit_marker = 1.0f;
    fx_flash(&game->fx, THUNDER_COLOR, 0.55f);
    fx_shake(&game->fx, 0.7f);
    fx_callout(&game->fx, "THUNDER!", THUNDER_COLOR);
    game_play_sound(game, SFX_THUNDER, 1.0f);
    extend_combo(game, struck);
    if (struck >= THUNDER_RAID_HITS) {
        net_send_raid(game, 1);
    }
    if (player->kills - kills_before >= STORM_CALLER_KILLS) {
        achievement_unlock(game, ACH_STORM_CALLER);
    }
}

void player_add_score(game_t *game, int score, sfVector2f position)
{
    player_t *player = &game->player;
    int multiplier = player_multiplier(player);
    int gained = score * multiplier * mode_info(game->mode)->score_scale;
    char text[POPUP_BUFFER];

    player->score += gained;
    player->score_pulse = 1.0f;
    snprintf(text, sizeof(text), "+%d", gained);
    fx_popup(&game->fx, vec2(position.x, position.y - 30.0f), text,
             2.0f + 0.25f * (float)multiplier, SCORE_COLOR);
}

void player_reward(game_t *game, int score, int scrap, sfVector2f position)
{
    player_t *player = &game->player;
    int magnet = player->upgrades[UPGRADE_MAGNET];
    float charge =
        (1.0f + CAPACITOR_BONUS * (float)player->upgrades[UPGRADE_CAPACITOR]) /
        THUNDER_KILLS;

    player_add_score(game, score, position);
    player->scrap += scrap * (MAGNET_STEPS + magnet) / MAGNET_STEPS;
    player->kills++;
    net_note_kill(game);
    player->thunder = math_clamp(player->thunder + charge, 0.0f, 1.0f);
    game->save.total_kills++;
    if (mode_info(game->mode)->time_limit > 0.0f) {
        game->time_left += RUSH_KILL_TIME;
    }
    achievement_unlock(game, ACH_FIRST_BLOOD);
    if (game->save.total_kills >= VETERAN_KILLS) {
        achievement_unlock(game, ACH_VETERAN);
    }
    if (player->scrap >= TYCOON_SCRAP) {
        achievement_unlock(game, ACH_TYCOON);
    }
}

void player_penalize(game_t *game, sfVector2f position)
{
    static const burst_t pop = {26, 300, 8, 0.7f, 400, {235, 70, 80, 255}};
    player_t *player = &game->player;

    player->score -= BALLOON_PENALTY;
    if (player->score < 0) {
        player->score = 0;
    }
    player->combo = 0;
    game_play_sound(game, SFX_DENY, 1.0f);
    fx_burst(&game->fx, position, pop);
    fx_flash(&game->fx, sfRed, 0.2f);
    fx_popup(&game->fx, vec2(position.x, position.y - 40.0f),
             "-500 MAIL DESTROYED!", 3.0f, PENALTY_COLOR);
}

void player_lose_pumpkin(game_t *game, sfVector2f position, const char *text)
{
    game->player.combo = 0;
    game_play_sound(game, SFX_PUMPKIN_LOST, 1.0f);
    fx_shake(&game->fx, 0.5f);
    fx_flash(&game->fx, sfRed, 0.25f);
    fx_popup(&game->fx, vec2(position.x, position.y - 90.0f), text, 3.0f,
             PENALTY_COLOR);
    if (mode_info(game->mode)->time_limit > 0.0f) {
        game->time_left -= RUSH_PUMPKIN_PENALTY;
        fx_callout(&game->fx, "-10 SECONDS!", PENALTY_COLOR);
    }
}

void player_note_rescue(game_t *game)
{
    game->player.rescues++;
    game->save.total_saved++;
    if (game->player.rescues >= GUARDIAN_RESCUES) {
        achievement_unlock(game, ACH_GUARDIAN);
    }
}

int player_clip_size(const player_t *player)
{
    return BASE_CLIP + CLIP_PER_LEVEL * player->upgrades[UPGRADE_CLIP];
}

float player_reload_time(const player_t *player)
{
    return BASE_RELOAD_TIME *
           powf(RELOAD_LEVEL_RATIO, (float)player->upgrades[UPGRADE_RELOAD]);
}

float player_blast_radius(const player_t *player)
{
    float radius =
        BASE_BLAST + BLAST_PER_LEVEL * (float)player->upgrades[UPGRADE_BLAST];

    if (player_has_effect(player, PICKUP_BLAST)) {
        radius += MEGA_BLAST_BONUS;
    }
    return radius;
}

int player_damage(const player_t *player)
{
    return 1 + player->upgrades[UPGRADE_DAMAGE];
}

int player_max_multiplier(const player_t *player)
{
    return MAX_MULTIPLIER + FRENZY_STEP * player->upgrades[UPGRADE_FRENZY];
}

int player_multiplier(const player_t *player)
{
    int multiplier = 1 + player->combo / HITS_PER_MULTIPLIER;
    int limit = player_max_multiplier(player);

    return (multiplier > limit) ? limit : multiplier;
}

float player_drop_chance(const player_t *player)
{
    return BASE_DROP_CHANCE +
           DROP_PER_LEVEL * (float)player->upgrades[UPGRADE_LUCK];
}

bool player_has_effect(const player_t *player, pickup_type_t type)
{
    return player->effects[type] > 0.0f;
}

float player_effect_scale(const player_t *player)
{
    return 1.0f + FUSE_PER_LEVEL * (float)player->upgrades[UPGRADE_FUSE];
}

float player_beam_scale(const player_t *player)
{
    return 1.0f -
           SCARECROW_PER_LEVEL * (float)player->upgrades[UPGRADE_SCARECROW];
}

int player_interest(const player_t *player)
{
    int level = player->upgrades[UPGRADE_SAVINGS];
    int interest = player->scrap * SAVINGS_PERCENT * level / 100;
    int limit = SAVINGS_CAP * level;

    return (interest > limit) ? limit : interest;
}

int player_wave_accuracy(const player_t *player)
{
    if (player->wave_shots == 0) {
        return 0;
    }
    return player->wave_hits * 100 / player->wave_shots;
}
