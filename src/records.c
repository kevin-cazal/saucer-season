/*
 * records.c - Records screen: best scores, lifetime stats, achievements.
 */
#include "records.h"

#include "game.h"
#include "text.h"

#include <stdio.h>

#define LEFT_X         70.0f
#define VALUE_X        470.0f
#define RIGHT_X        560.0f
#define DESCRIPTION_X  800.0f
#define FIRST_ROW_Y    150.0f
#define ROW_H          30.0f
#define RECORDS_BUFFER 48

static const sfColor OVERLAY = {8, 10, 24, 215};
static const sfColor TITLE_COLOR = {255, 210, 90, 255};
static const sfColor LABEL = {210, 218, 240, 255};
static const sfColor LOCKED = {96, 102, 128, 255};

static void draw_row(draw_t *draw, const char *label, const char *value,
                     int row)
{
    float y = FIRST_ROW_Y + (float)row * ROW_H;

    text_draw(draw, label, vec2(LEFT_X, y), text_style(2.5f, LABEL, TEXT_LEFT));
    text_draw(draw, value, vec2(VALUE_X, y),
              text_style(2.5f, sfWhite, TEXT_RIGHT));
}

static void draw_number(draw_t *draw, const char *label, int value, int row)
{
    char text[RECORDS_BUFFER];

    snprintf(text, sizeof(text), "%d", value);
    draw_row(draw, label, text, row);
}

static void draw_scores(const game_t *game, draw_t *draw)
{
    const save_t *save = &game->save;
    char text[RECORDS_BUFFER];

    text_draw(draw, "BEST RUNS", vec2(LEFT_X, FIRST_ROW_Y - 44.0f),
              text_style(3.0f, TITLE_COLOR, TEXT_LEFT));
    for (int mode = 0; mode < MODE_SOLO_COUNT; mode++) {
        snprintf(text, sizeof(text), "%d  (WAVE %d)", save->high_scores[mode],
                 save->best_waves[mode]);
        draw_row(draw, mode_info((mode_id_t)mode)->name, text, mode);
    }
    text_draw(draw, "LIFETIME", vec2(LEFT_X, FIRST_ROW_Y + ROW_H * 4.0f),
              text_style(3.0f, TITLE_COLOR, TEXT_LEFT));
    draw_number(draw, "RUNS PLAYED", save->total_runs, 6);
    draw_number(draw, "SAUCERS DESTROYED", save->total_kills, 7);
    draw_number(draw, "PUMPKINS RESCUED", save->total_saved, 8);
    draw_number(draw, "MOTHERSHIPS DOWN", save->total_bosses, 9);
}

static void draw_achievements(const game_t *game, draw_t *draw)
{
    char text[RECORDS_BUFFER];

    snprintf(text, sizeof(text), "ACHIEVEMENTS %d / %d",
             achievement_count_unlocked(&game->save), ACH_COUNT);
    text_draw(draw, text, vec2(RIGHT_X, FIRST_ROW_Y - 44.0f),
              text_style(3.0f, TITLE_COLOR, TEXT_LEFT));
    for (int id = 0; id < ACH_COUNT; id++) {
        const achievement_info_t *info = achievement_info((achievement_id_t)id);
        bool unlocked =
            achievement_is_unlocked(&game->save, (achievement_id_t)id);
        float y = FIRST_ROW_Y + (float)id * ROW_H;

        text_draw(draw, info->name, vec2(RIGHT_X, y),
                  text_style(2.5f, unlocked ? TITLE_COLOR : LOCKED, TEXT_LEFT));
        text_draw(draw, info->description, vec2(DESCRIPTION_X, y + 3.0f),
                  text_style(2.0f, unlocked ? LABEL : LOCKED, TEXT_LEFT));
    }
}

void records_draw(const game_t *game, draw_t *draw)
{
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};

    draw_rect(draw, screen, OVERLAY);
    text_draw(draw, "RECORDS", vec2(SCREEN_W * 0.5f, 26.0f),
              text_style(8.0f, TITLE_COLOR, TEXT_CENTER));
    draw_scores(game, draw);
    draw_achievements(game, draw);
    text_draw(draw, "CLICK TO GO BACK", vec2(SCREEN_W * 0.5f, 660.0f),
              text_style(3.0f, sfWhite, TEXT_CENTER));
}
