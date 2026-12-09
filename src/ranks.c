/*
 * ranks.c - Leaderboard screen: online best runs and the player's name.
 */
#include "ranks.h"

#include "game.h"
#include "text.h"
#include "ui.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TAB_W        250.0f
#define TAB_H        38.0f
#define TAB_GAP      16.0f
#define TABS_Y       112.0f
#define ROWS_Y       186.0f
#define ROW_H        32.0f
#define RANK_X       330.0f
#define NAME_X       380.0f
#define SCORE_X      780.0f
#define WAVE_X       950.0f
#define NAME_Y       548.0f
#define BACK_W       260.0f
#define BACK_Y       640.0f
#define BACKSPACE    8u
#define CURSOR_RATE  6.0f
#define RANKS_BUFFER 72
#define DEFAULT_NAME "PLAYER"

static const sfColor OVERLAY = {8, 10, 24, 215};
static const sfColor TITLE_COLOR = {255, 210, 90, 255};
static const sfColor LABEL = {200, 208, 235, 255};
static const sfColor MINE = {120, 240, 130, 255};

sfFloatRect ranks_widget_rect(int widget)
{
    float tabs_w = (float)MODE_SOLO_COUNT * (TAB_W + TAB_GAP) - TAB_GAP;
    sfFloatRect rect = {(SCREEN_W - tabs_w) * 0.5f +
                            (float)widget * (TAB_W + TAB_GAP),
                        TABS_Y, TAB_W, TAB_H};
    sfFloatRect back = {(SCREEN_W - BACK_W) * 0.5f, BACK_Y, BACK_W, TAB_H};

    return (widget == RANKS_BACK) ? back : rect;
}

int ranks_hovered(const game_t *game)
{
    for (int i = 0; i < RANKS_WIDGET_COUNT; i++) {
        if (ui_contains(ranks_widget_rect(i), game->mouse)) {
            return i;
        }
    }
    return UI_NO_WIDGET;
}

void ranks_open(game_t *game)
{
    game_open_screen(game, STATE_RANKS);
    board_fetch(game, (mode_id_t)game->board.shown_mode);
}

void ranks_leave(game_t *game)
{
    if (!scores_name_is_valid(game->save.name)) {
        snprintf(game->save.name, sizeof(game->save.name), "%s", DEFAULT_NAME);
    }
    save_store(&game->save); /* A lost name is not worth a crash. */
    game_open_screen(game, STATE_MENU);
}

void ranks_click(game_t *game)
{
    int widget = ranks_hovered(game);

    if (widget == RANKS_BACK) {
        ranks_leave(game);
    } else if (widget != UI_NO_WIDGET) {
        game->board.shown_mode = widget;
        board_fetch(game, (mode_id_t)widget);
    }
}

void ranks_type(game_t *game, unsigned character)
{
    char *name = game->save.name;
    size_t length = strlen(name);
    char typed[2] = {'\0', '\0'};

    if (character == BACKSPACE) {
        if (length > 0) {
            name[length - 1] = '\0';
        }
        return;
    }
    if (character > 127 || length + 1 >= sizeof(game->save.name)) {
        return;
    }
    typed[0] = (char)toupper((int)character);
    if (scores_name_is_valid(typed)) {
        name[length] = typed[0];
        name[length + 1] = '\0';
    }
}

static void draw_entry(const game_t *game, draw_t *draw, int row)
{
    const score_table_t *table = &game->board.tables[game->board.shown_mode];
    const score_entry_t *entry = &table->entries[row];
    float y = ROWS_Y + (float)row * ROW_H;
    bool mine = (strcmp(entry->name, game->save.name) == 0);
    sfColor color = mine ? MINE : sfWhite;
    char text[RANKS_BUFFER];

    snprintf(text, sizeof(text), "%d", row + 1);
    text_draw(draw, text, vec2(RANK_X, y), text_style(3.0f, LABEL, TEXT_RIGHT));
    if (row >= table->count) {
        text_draw(draw, "---", vec2(NAME_X, y),
                  text_style(3.0f, LABEL, TEXT_LEFT));
        return;
    }
    text_draw(draw, entry->name, vec2(NAME_X, y),
              text_style(3.0f, color, TEXT_LEFT));
    snprintf(text, sizeof(text), "%d", entry->score);
    text_draw(draw, text, vec2(SCORE_X, y),
              text_style(3.0f, color, TEXT_RIGHT));
    snprintf(text, sizeof(text), "WAVE %d", entry->wave);
    text_draw(draw, text, vec2(WAVE_X, y), text_style(2.0f, LABEL, TEXT_RIGHT));
}

/* The player's name, editable, with a blinking cursor. */
static void draw_name(const game_t *game, draw_t *draw)
{
    bool cursor = sinf(game->time * CURSOR_RATE) > 0.0f;
    char text[RANKS_BUFFER];

    snprintf(text, sizeof(text), "YOUR NAME: %s%s", game->save.name,
             cursor ? "_" : " ");
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, NAME_Y),
              text_style(3.0f, MINE, TEXT_CENTER));
    text_draw(draw, "TYPE TO CHANGE IT - LETTERS, DIGITS, - AND _",
              vec2(SCREEN_W * 0.5f, NAME_Y + 32.0f),
              text_style(2.0f, LABEL, TEXT_CENTER));
}

void ranks_draw(const game_t *game, draw_t *draw)
{
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};
    int hovered = ranks_hovered(game);

    draw_rect(draw, screen, OVERLAY);
    text_draw(draw, "LEADERBOARD", vec2(SCREEN_W * 0.5f, 26.0f),
              text_style(8.0f, TITLE_COLOR, TEXT_CENTER));
    for (int mode = 0; mode < MODE_SOLO_COUNT; mode++) {
        ui_button(draw, ranks_widget_rect(mode),
                  mode_info((mode_id_t)mode)->name,
                  mode == hovered || mode == game->board.shown_mode);
    }
    for (int row = 0; row < SCORES_TABLE_SIZE; row++) {
        draw_entry(game, draw, row);
    }
    draw_name(game, draw);
    text_draw(draw, board_status_text(game),
              vec2(SCREEN_W * 0.5f, NAME_Y + 60.0f),
              text_style(2.0f, TITLE_COLOR, TEXT_CENTER));
    ui_button(draw, ranks_widget_rect(RANKS_BACK), "BACK",
              hovered == RANKS_BACK);
}
