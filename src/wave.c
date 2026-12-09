/*
 * wave.c - Wave director: decides what spawns and when.
 */
#include "wave.h"

#include "achievement.h"
#include "boss.h"
#include "game.h"

#define INTRO_TIME           2.4f
#define QUICK_INTRO_TIME     1.2f /* Modes without a shop keep the pace up. */
#define DEADEYE_MIN_SHOTS    8
#define LONE_HERO_WAVE       6
#define BASE_ENEMY_COUNT     8
#define ENEMIES_PER_WAVE     2
#define BOSS_ESCORT_COUNT    6
#define COOP_SPAWN_PERCENT   150 /* Two guns: bigger waves. */
#define BASE_INTERVAL        1.5f
#define INTERVAL_PER_WAVE    0.08f
#define MIN_INTERVAL         0.45f
#define BOSS_INTERVAL_SCALE  2.2f
#define SPEED_PER_WAVE       0.05f
#define MAX_SPEED_SCALE      2.0f
#define PUMPKIN_BONUS        50
#define PUMPKIN_SCRAP        10
#define SHARPSHOOTER_PERCENT 75
#define SHARPSHOOTER_BONUS   300
#define SHARPSHOOTER_SCRAP   25
#define GENERIC_TIP_COUNT    3

/* How likely each enemy type is to be picked for a spawn. */
typedef struct {
    int first_wave; /* 0 = never spawned by the director. */
    float weight;
    float weight_per_wave;
    float max_weight;
} spawn_rule_t;

static const spawn_rule_t SPAWN_RULES[ENEMY_TYPE_COUNT] = {
    [ENEMY_SCOUT] = {1, 10.0f, 0.0f, 10.0f},
    [ENEMY_DARTER] = {2, 4.0f, 0.4f, 8.0f},
    [ENEMY_TANK] = {3, 2.5f, 0.3f, 6.0f},
    [ENEMY_SPLITTER] = {4, 3.0f, 0.3f, 6.0f},
    [ENEMY_GOLD] = {2, 0.6f, 0.0f, 0.6f},
    [ENEMY_ABDUCTOR] = {1, 1.5f, 0.6f, 9.0f},
    [ENEMY_CLOAKER] = {6, 2.0f, 0.2f, 5.0f},
    [ENEMY_SHIELDED] = {7, 2.0f, 0.2f, 5.0f},
    [ENEMY_BOMBER] = {8, 1.5f, 0.15f, 4.0f},
    [ENEMY_BALLOON] = {3, 1.5f, 0.0f, 1.5f},
};

static float spawn_weight(enemy_type_t type, int wave_number)
{
    const spawn_rule_t *rule = &SPAWN_RULES[type];
    float weight = rule->weight + rule->weight_per_wave * (float)wave_number;

    if (rule->first_wave == 0 || wave_number < rule->first_wave) {
        return 0.0f;
    }
    return (weight > rule->max_weight) ? rule->max_weight : weight;
}

static enemy_type_t pick_enemy_type(game_t *game)
{
    int number = game->wave.number;
    float total = 0.0f;
    float roll = 0.0f;

    for (int type = 0; type < ENEMY_TYPE_COUNT; type++) {
        total += spawn_weight((enemy_type_t)type, number);
    }
    roll = rng_range(&game->rng, 0.0f, total);
    for (int type = 0; type < ENEMY_TYPE_COUNT; type++) {
        roll -= spawn_weight((enemy_type_t)type, number);
        if (roll < 0.0f) {
            return (enemy_type_t)type;
        }
    }
    return ENEMY_SCOUT;
}

static float spawn_interval(const wave_t *wave)
{
    float interval = BASE_INTERVAL - INTERVAL_PER_WAVE * (float)wave->number;

    if (interval < MIN_INTERVAL) {
        interval = MIN_INTERVAL;
    }
    return wave->boss ? interval * BOSS_INTERVAL_SCALE : interval;
}

/* Moves the scenery to the location of this wave, announcing arrivals. */
static void travel(game_t *game, int number)
{
    theme_id_t theme =
        (theme_id_t)(((number - 1) / WAVE_BOSS_PERIOD) % THEME_COUNT);

    if (theme == game->scene.theme) {
        return;
    }
    scene_set_theme(&game->scene, theme);
    if (number > 1) {
        fx_flash(&game->fx, sfWhite, 0.7f);
        fx_callout(&game->fx, scene_theme_name(theme), sfWhite);
    }
    if (theme == THEME_FROST) {
        achievement_unlock(game, ACH_GLOBETROTTER);
    }
}

void wave_begin(game_t *game, int number)
{
    wave_t *wave = &game->wave;
    float speed = 1.0f + SPEED_PER_WAVE * (float)(number - 1);

    wave->number = number;
    wave->boss = (number % WAVE_BOSS_PERIOD == 0);
    wave->to_spawn = wave->boss ? BOSS_ESCORT_COUNT + number
                                : BASE_ENEMY_COUNT + ENEMIES_PER_WAVE * number;
    if (net_is_coop(game)) {
        wave->to_spawn = wave->to_spawn * COOP_SPAWN_PERCENT / 100;
    }
    wave->spawn_timer = 0.0f;
    wave->intro_timer =
        mode_info(game->mode)->shop ? INTRO_TIME : QUICK_INTRO_TIME;
    wave->speed_scale = (speed > MAX_SPEED_SCALE) ? MAX_SPEED_SCALE : speed;
    wave->bonus_score = 0;
    wave->sharpshooter = false;
    player_begin_wave(&game->player);
    travel(game, number);
    game_play_sound(game, SFX_WAVE_START, 1.0f);
    audio_play_music(game->audio, wave->boss ? MUSIC_BOSS : MUSIC_CALM);
    if (wave->boss) {
        enemy_spawn(game, ENEMY_BOSS);
    }
}

void wave_update(game_t *game, float dt)
{
    wave_t *wave = &game->wave;

    if (wave->intro_timer > 0.0f) {
        wave->intro_timer -= dt;
        return;
    }
    wave->spawn_timer -= dt;
    if (wave->spawn_timer > 0.0f || wave->to_spawn <= 0) {
        return;
    }
    if (enemy_spawn(game, pick_enemy_type(game)) != NULL) {
        wave->to_spawn--;
    }
    wave->spawn_timer =
        spawn_interval(wave) * rng_range(&game->rng, 0.6f, 1.3f);
}

bool wave_is_cleared(const game_t *game)
{
    const wave_t *wave = &game->wave;

    return wave->intro_timer <= 0.0f && wave->to_spawn <= 0 &&
           enemies_count(game) == 0;
}

void wave_stop_spawning(game_t *game)
{
    game->wave.to_spawn = 0;
}

void wave_award_bonus(game_t *game)
{
    wave_t *wave = &game->wave;
    player_t *player = &game->player;
    int pumpkins = field_alive_count(&game->field);
    int accuracy = player_wave_accuracy(player);

    wave->bonus_score = pumpkins * PUMPKIN_BONUS * wave->number;
    wave->sharpshooter = (accuracy >= SHARPSHOOTER_PERCENT);
    player->scrap += pumpkins * PUMPKIN_SCRAP + player_interest(player);
    if (wave->sharpshooter) {
        wave->bonus_score += SHARPSHOOTER_BONUS * wave->number;
        player->scrap += SHARPSHOOTER_SCRAP;
    }
    wave->bonus_score *= mode_info(game->mode)->score_scale;
    player->score += wave->bonus_score;
    field_cheer(&game->field);
    if (accuracy == 100 && player->wave_shots >= DEADEYE_MIN_SHOTS) {
        achievement_unlock(game, ACH_SHARPSHOOTER);
    }
    if (game->mode == MODE_LAST_STAND && wave->number >= LONE_HERO_WAVE) {
        achievement_unlock(game, ACH_LONE_HERO);
    }
}

const char *wave_tip(int number)
{
    static const char *const generic[GENERIC_TIP_COUNT] = {
        "SHOOT SUPPLY CRATES TO GRAB POWER-UPS",
        "GOLDEN SAUCERS ALWAYS DROP A CRATE",
        "NEVER MISS: STREAKS MULTIPLY YOUR SCORE",
    };

    if (number % WAVE_BOSS_PERIOD == 0) {
        return boss_info(boss_kind_for_wave(number))->tip;
    }
    switch (number) {
    case 1:
        return "RED ABDUCTORS STEAL PUMPKINS - SHOOT THEM DOWN!";
    case 2:
        return "KILLS CHARGE THE THUNDER - PRESS SPACE TO UNLEASH IT";
    case 3:
        return "DO NOT SHOOT THE MAIL BALLOONS";
    case 4:
        return "SPLITTERS BREAK INTO TWO MINIS";
    case 6:
        return "CLOAKERS FADE OUT - REMEMBER WHERE THEY WERE";
    case 7:
        return "SHIELDS SOAK UP ONE HIT, THEN RECHARGE";
    case 8:
        return "BOMBERS DROP BOMBS - SHOOT THEM BEFORE THEY LAND";
    default:
        return generic[number % GENERIC_TIP_COUNT];
    }
}
