/*
 * controls.c - Controller screen: choose the button of each action.
 */
#include "controls.h"

#include "game.h"
#include "text.h"
#include "ui.h"

#include <stdio.h>

#define ROW_W           560.0f
#define ROW_H           40.0f
#define ROW_GAP         8.0f
#define ROWS_TOP        170.0f
#define CONTROLS_BUFFER 48

static const sfColor OVERLAY = {8, 10, 24, 200};
static const sfColor TITLE_COLOR = {255, 210, 90, 255};
static const sfColor LABEL = {210, 218, 240, 255};
static const sfColor MISSING = {255, 150, 110, 255};
static const sfColor FOUND = {120, 240, 130, 255};

sfFloatRect controls_row_rect(int row)
{
    sfFloatRect rect = {(SCREEN_W - ROW_W) * 0.5f,
                        ROWS_TOP + (float)row * (ROW_H + ROW_GAP), ROW_W,
                        ROW_H};

    return rect;
}

int controls_hovered(const game_t *game)
{
    for (int i = 0; i < CONTROLS_ROW_COUNT; i++) {
        if (ui_contains(controls_row_rect(i), game->mouse)) {
            return i;
        }
    }
    return UI_NO_WIDGET;
}

void controls_click(game_t *game)
{
    pad_binds_t *binds = &game->save.settings.pad;
    int row = controls_hovered(game);

    if (row == UI_NO_WIDGET) {
        return;
    }
    game->pad.listening = PAD_NO_ACTION;
    game_play_sound(game, SFX_BUY, 1.0f);
    if (row == CONTROLS_BACK) {
        game_open_screen(game, STATE_OPTIONS);
    } else if (row == CONTROLS_RESET) {
        pad_set_defaults(binds);
        save_store(&game->save);
    } else if (row == CONTROLS_SPEED) {
        binds->speed = binds->speed % PAD_MAX_SPEED + 1;
        save_store(&game->save);
    } else if (row == CONTROLS_ASSIST) {
        binds->assist = !binds->assist;
        save_store(&game->save);
    } else {
        pad_listen(&game->pad, (pad_action_t)row);
    }
}

static void format_row(const game_t *game, int row, char *text, size_t size)
{
    const pad_binds_t *binds = &game->save.settings.pad;

    if (row == CONTROLS_BACK) {
        snprintf(text, size, "BACK");
    } else if (row == CONTROLS_RESET) {
        snprintf(text, size, "RESET TO DEFAULTS");
    } else if (row == CONTROLS_SPEED) {
        snprintf(text, size, "STICK SPEED: %d / %d", binds->speed,
                 PAD_MAX_SPEED);
    } else if (row == CONTROLS_ASSIST) {
        snprintf(text, size, "AIM TRACKING: %s", binds->assist ? "ON" : "OFF");
    } else if (row == game->pad.listening) {
        snprintf(text, size, "%s: PRESS A BUTTON...",
                 pad_action_name((pad_action_t)row));
    } else {
        snprintf(text, size, "%s: BUTTON %d",
                 pad_action_name((pad_action_t)row), binds->buttons[row] + 1);
    }
}

void controls_draw(const game_t *game, draw_t *draw)
{
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};
    int hovered = controls_hovered(game);
    char text[CONTROLS_BUFFER];

    draw_rect(draw, screen, OVERLAY);
    text_draw(draw, "CONTROLLER", vec2(SCREEN_W * 0.5f, 70.0f),
              text_style(8.0f, TITLE_COLOR, TEXT_CENTER));
    text_draw(
        draw,
        game->pad_connected ? "CONTROLLER CONNECTED"
                            : "NO CONTROLLER FOUND - PLUG ONE IN",
        vec2(SCREEN_W * 0.5f, 140.0f),
        text_style(2.0f, game->pad_connected ? FOUND : MISSING, TEXT_CENTER));
    for (int i = 0; i < CONTROLS_ROW_COUNT; i++) {
        format_row(game, i, text, sizeof(text));
        ui_button(draw, controls_row_rect(i), text,
                  i == hovered || i == game->pad.listening);
    }
    text_draw(draw, "THE LEFT STICK MOVES THE CROSSHAIR - CLICK AN ACTION,",
              vec2(SCREEN_W * 0.5f, 620.0f),
              text_style(2.0f, LABEL, TEXT_CENTER));
    text_draw(draw, "THEN PRESS THE BUTTON YOU WANT FOR IT",
              vec2(SCREEN_W * 0.5f, 644.0f),
              text_style(2.0f, LABEL, TEXT_CENTER));
}
