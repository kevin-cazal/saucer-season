/*
 * options.c - Settings screen: volume, music, screen shake, fullscreen.
 */
#include "options.h"

#include "game.h"
#include "text.h"
#include "ui.h"

#include <stdio.h>

#define ROW_W          520.0f
#define ROW_H          52.0f
#define ROW_GAP        10.0f
#define ROWS_TOP       210.0f
#define OPTIONS_BUFFER 40

static const sfColor OVERLAY = {8, 10, 24, 200};
static const sfColor TITLE_COLOR = {255, 210, 90, 255};
static const sfColor LABEL = {210, 218, 240, 255};

sfFloatRect options_row_rect(option_t option)
{
    sfFloatRect rect = {(SCREEN_W - ROW_W) * 0.5f,
                        ROWS_TOP + (float)option * (ROW_H + ROW_GAP), ROW_W,
                        ROW_H};

    return rect;
}

int options_hovered(const game_t *game)
{
    for (int i = 0; i < OPTION_COUNT; i++) {
        if (ui_contains(options_row_rect((option_t)i), game->mouse)) {
            return i;
        }
    }
    return UI_NO_WIDGET;
}

void options_click(game_t *game)
{
    settings_t *settings = &game->save.settings;

    switch (options_hovered(game)) {
    case OPTION_VOLUME:
        settings->volume = (settings->volume + 1) % (SETTINGS_MAX_VOLUME + 1);
        break;
    case OPTION_MUSIC:
        settings->music = !settings->music;
        break;
    case OPTION_SHAKE:
        settings->shake = !settings->shake;
        break;
    case OPTION_FULLSCREEN:
        settings->fullscreen = !settings->fullscreen;
        break;
    case OPTION_CONTROLLER:
        game_open_screen(game, STATE_CONTROLS);
        return;
    case OPTION_BACK:
        game_open_screen(game, STATE_MENU);
        return;
    default:
        return;
    }
    game_apply_settings(game);
    save_store(&game->save);
    game_play_sound(game, SFX_BUY, 1.0f);
}

static void format_row(const settings_t *settings, option_t option, char *text,
                       size_t size)
{
    switch (option) {
    case OPTION_VOLUME:
        snprintf(text, size, "VOLUME: %d / %d", settings->volume,
                 SETTINGS_MAX_VOLUME);
        break;
    case OPTION_MUSIC:
        snprintf(text, size, "MUSIC: %s", settings->music ? "ON" : "OFF");
        break;
    case OPTION_SHAKE:
        snprintf(text, size, "SCREEN SHAKE: %s",
                 settings->shake ? "ON" : "OFF");
        break;
    case OPTION_FULLSCREEN:
        snprintf(text, size, "FULLSCREEN: %s",
                 settings->fullscreen ? "ON" : "OFF");
        break;
    case OPTION_CONTROLLER:
        snprintf(text, size, "CONTROLLER...");
        break;
    default:
        snprintf(text, size, "BACK");
        break;
    }
}

void options_draw(const game_t *game, draw_t *draw)
{
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};
    int hovered = options_hovered(game);
    char text[OPTIONS_BUFFER];

    draw_rect(draw, screen, OVERLAY);
    text_draw(draw, "OPTIONS", vec2(SCREEN_W * 0.5f, 90.0f),
              text_style(9.0f, TITLE_COLOR, TEXT_CENTER));
    for (int i = 0; i < OPTION_COUNT; i++) {
        format_row(&game->save.settings, (option_t)i, text, sizeof(text));
        ui_button(draw, options_row_rect((option_t)i), text, i == hovered);
    }
    text_draw(draw, "CLICK A SETTING TO CHANGE IT",
              vec2(SCREEN_W * 0.5f, 600.0f),
              text_style(2.0f, LABEL, TEXT_CENTER));
}
