/*
 * menu.c - Title screen: mode selection and access to the other screens.
 */
#include "menu.h"

#include "game.h"
#include "ranks.h"
#include "text.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>

#define TITLE_SCALE   11.0f
#define TITLE_ADVANCE 6.0f /* Font pixels between two letters. */
#define TITLE_TOP     56.0f
#define TITLE_WOBBLE  9.0f
#define BUTTON_W      340.0f
#define BUTTON_H      36.0f
#define BUTTON_GAP    8.0f
#define BUTTONS_TOP   230.0f
#define INFO_Y                                                                 \
    (BUTTONS_TOP + (float)MENU_BUTTON_COUNT * (BUTTON_H + BUTTON_GAP) + 2.0f)
#define MENU_BUFFER 72

static const char *const BUTTON_LABELS[MENU_BUTTON_COUNT] = {
    [MENU_CLASSIC] = "CLASSIC",       [MENU_RUSH] = "RUSH",
    [MENU_LAST_STAND] = "LAST STAND", [MENU_RECORDS] = "RECORDS",
    [MENU_RANKS] = "LEADERBOARD",     [MENU_OPTIONS] = "OPTIONS",
    [MENU_ONLINE] = "ONLINE",         [MENU_QUIT] = "QUIT",
};

static const sfColor TITLE_HOT = {255, 120, 50, 255};
static const sfColor TITLE_WARM = {255, 225, 90, 255};
static const sfColor LABEL = {210, 218, 240, 255};

sfFloatRect menu_button_rect(menu_button_t button)
{
    sfFloatRect rect = {(SCREEN_W - BUTTON_W) * 0.5f,
                        BUTTONS_TOP + (float)button * (BUTTON_H + BUTTON_GAP),
                        BUTTON_W, BUTTON_H};

    return rect;
}

int menu_hovered(const game_t *game)
{
    for (int i = 0; i < MENU_BUTTON_COUNT; i++) {
        if (ui_contains(menu_button_rect((menu_button_t)i), game->mouse)) {
            return i;
        }
    }
    return UI_NO_WIDGET;
}

void menu_click(game_t *game)
{
    switch (menu_hovered(game)) {
    case MENU_CLASSIC:
        game_start_run(game, MODE_CLASSIC);
        break;
    case MENU_RUSH:
        game_start_run(game, MODE_RUSH);
        break;
    case MENU_LAST_STAND:
        game_start_run(game, MODE_LAST_STAND);
        break;
    case MENU_RECORDS:
        game_open_screen(game, STATE_RECORDS);
        break;
    case MENU_RANKS:
        ranks_open(game);
        break;
    case MENU_OPTIONS:
        game_open_screen(game, STATE_OPTIONS);
        break;
    case MENU_ONLINE:
        game_open_screen(game, STATE_ONLINE);
        break;
    case MENU_QUIT:
        game_quit(game);
        break;
    default:
        break;
    }
}

/* Title whose letters bounce and change color one after the other. */
static void draw_title(draw_t *draw, float time)
{
    const char *title = GAME_TITLE;
    float left = (SCREEN_W - text_width(title, TITLE_SCALE)) * 0.5f;

    for (int i = 0; title[i] != '\0'; i++) {
        const char letter[2] = {title[i], '\0'};
        float wave = sinf(time * 2.5f + (float)i * 0.6f);
        sfVector2f position =
            vec2(left + (float)i * TITLE_ADVANCE * TITLE_SCALE,
                 TITLE_TOP + wave * TITLE_WOBBLE);
        sfColor color = color_lerp(TITLE_HOT, TITLE_WARM, wave * 0.5f + 0.5f);

        text_draw(draw, letter, position,
                  text_style(TITLE_SCALE, color, TEXT_LEFT));
    }
}

/* Line under the buttons: details of the hovered mode, or progress. */
static void draw_info(const game_t *game, draw_t *draw, int hovered)
{
    char text[MENU_BUFFER];

    if (hovered >= MENU_CLASSIC && hovered <= MENU_LAST_STAND) {
        const mode_info_t *mode = mode_info((mode_id_t)hovered);

        snprintf(text, sizeof(text), "%s     BEST %d", mode->tagline,
                 game->save.high_scores[hovered]);
    } else {
        snprintf(text, sizeof(text), "ACHIEVEMENTS %d / %d",
                 achievement_count_unlocked(&game->save), ACH_COUNT);
    }
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, INFO_Y),
              text_style(2.0f, LABEL, TEXT_CENTER));
}

void menu_draw(const game_t *game, draw_t *draw)
{
    int hovered = menu_hovered(game);

    draw_title(draw, game->time);
    text_draw(draw, "DEFEND THE PUMPKIN PATCH", vec2(SCREEN_W * 0.5f, 168.0f),
              text_style(4.0f, sfWhite, TEXT_CENTER));
    for (int i = 0; i < MENU_BUTTON_COUNT; i++) {
        ui_button(draw, menu_button_rect((menu_button_t)i), BUTTON_LABELS[i],
                  i == hovered);
    }
    draw_info(game, draw, hovered);
}
