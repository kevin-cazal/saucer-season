/*
 * achievement.c - Persistent achievements and their on-screen toasts.
 */
#include "achievement.h"

#include "game.h"
#include "text.h"
#include "ui.h"

#define TOAST_LIFETIME 4.0f
#define TOAST_SLIDE    0.3f /* Seconds of slide-in and slide-out. */
#define TOAST_W        430.0f
#define TOAST_H        58.0f
#define TOAST_TOP      110.0f
#define TOAST_GAP      8.0f

static const achievement_info_t ACHIEVEMENT_INFOS[ACH_COUNT] = {
    [ACH_FIRST_BLOOD] = {"FIRST BLOOD", "DESTROY YOUR FIRST SAUCER"},
    [ACH_COMBO_MASTER] = {"COMBO MASTER", "REACH THE X8 MULTIPLIER"},
    [ACH_ON_FIRE] = {"ON FIRE", "LAND 30 HITS WITHOUT A MISS"},
    [ACH_MULTI_KILL] = {"TWO BIRDS", "HIT 3 TARGETS WITH ONE SHOT"},
    [ACH_GOLD_RUSH] = {"GOLD RUSH", "SHOOT DOWN A GOLDEN SAUCER"},
    [ACH_GUARDIAN] = {"GUARDIAN", "RESCUE 5 PUMPKINS IN ONE RUN"},
    [ACH_SHARPSHOOTER] = {"DEADEYE", "CLEAR A WAVE WITH 100% ACCURACY"},
    [ACH_STORM_CALLER] = {"STORM CALLER", "DESTROY 5 SAUCERS WITH ONE THUNDER"},
    [ACH_BOSS_SLAYER] = {"BOSS SLAYER", "DESTROY A MOTHERSHIP"},
    [ACH_GLOBETROTTER] = {"GLOBETROTTER", "REACH FROSTPINE VALLEY"},
    [ACH_SPEED_DEMON] = {"SPEED DEMON", "SCORE 40000 IN RUSH MODE"},
    [ACH_LONE_HERO] = {"LONE HERO", "CLEAR WAVE 6 IN LAST STAND"},
    [ACH_TYCOON] = {"TYCOON", "HOLD 400 SCRAP AT ONCE"},
    [ACH_VETERAN] = {"VETERAN", "DESTROY 1000 SAUCERS IN TOTAL"},
};

static const sfColor TOAST_BORDER = {255, 210, 90, 255};
static const sfColor TOAST_FILL = {30, 36, 64, 240};
static const sfColor TOAST_TEXT = {200, 208, 235, 255};

const achievement_info_t *achievement_info(achievement_id_t id)
{
    return &ACHIEVEMENT_INFOS[id];
}

bool achievement_is_unlocked(const save_t *save, achievement_id_t id)
{
    return (save->achievements & (1u << (unsigned)id)) != 0;
}

int achievement_count_unlocked(const save_t *save)
{
    int count = 0;

    for (int id = 0; id < ACH_COUNT; id++) {
        if (achievement_is_unlocked(save, (achievement_id_t)id)) {
            count++;
        }
    }
    return count;
}

/* Reuses the toast that is closest to disappearing. */
static toast_t *oldest_toast(game_t *game)
{
    toast_t *oldest = &game->toasts[0];

    for (int i = 1; i < MAX_TOASTS; i++) {
        if (game->toasts[i].life < oldest->life) {
            oldest = &game->toasts[i];
        }
    }
    return oldest;
}

void achievement_unlock(game_t *game, achievement_id_t id)
{
    toast_t *toast = NULL;

    if (achievement_is_unlocked(&game->save, id)) {
        return;
    }
    game->save.achievements |= 1u << (unsigned)id;
    save_store(&game->save); /* Retried at the end of the run anyway. */
    toast = oldest_toast(game);
    toast->id = id;
    toast->life = TOAST_LIFETIME;
    game_play_sound(game, SFX_TOAST, 1.0f);
}

void achievements_update(game_t *game, float dt)
{
    for (int i = 0; i < MAX_TOASTS; i++) {
        game->toasts[i].life -= dt;
    }
}

static void draw_toast(draw_t *draw, const toast_t *toast, float top)
{
    const achievement_info_t *info = achievement_info(toast->id);
    float age = TOAST_LIFETIME - toast->life;
    float shown = math_clamp(age / TOAST_SLIDE, 0.0f, 1.0f) *
                  math_clamp(toast->life / TOAST_SLIDE, 0.0f, 1.0f);
    sfFloatRect panel = {SCREEN_W - (TOAST_W + 16.0f) * shown, top, TOAST_W,
                         TOAST_H};

    ui_panel(draw, panel, TOAST_BORDER, TOAST_FILL);
    text_draw(draw, "ACHIEVEMENT UNLOCKED",
              vec2(panel.left + 14.0f, panel.top + 9.0f),
              text_style(2.0f, TOAST_TEXT, TEXT_LEFT));
    text_draw(draw, info->name, vec2(panel.left + 14.0f, panel.top + 28.0f),
              text_style(3.0f, TOAST_BORDER, TEXT_LEFT));
}

void achievements_draw_toasts(const game_t *game, draw_t *draw)
{
    float top = TOAST_TOP;

    for (int i = 0; i < MAX_TOASTS; i++) {
        if (game->toasts[i].life > 0.0f) {
            draw_toast(draw, &game->toasts[i], top);
            top += TOAST_H + TOAST_GAP;
        }
    }
}
