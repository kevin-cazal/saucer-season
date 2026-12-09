/*
 * online.c - Lobby screen: host or join a co-op or versus game.
 */
#include "online.h"

#include "game.h"
#include "text.h"
#include "ui.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define BUTTON_W      420.0f
#define BUTTON_H      46.0f
#define BUTTON_GAP    14.0f
#define BUTTONS_TOP   196.0f
#define FIELD_Y       452.0f
#define FIELD_W       560.0f
#define FIELD_H       44.0f
#define STATUS_Y      620.0f
#define BACKSPACE     8u
#define CURSOR_RATE   6.0f
#define ONLINE_BUFFER (NET_ADDRESS_LENGTH + 16)

static const char *const BUTTON_LABELS[ONLINE_BUTTON_COUNT] = {
    [ONLINE_HOST_COOP] = "HOST CO-OP",
    [ONLINE_HOST_VERSUS] = "HOST VERSUS",
    [ONLINE_JOIN] = "JOIN A GAME",
    [ONLINE_BACK] = "BACK",
};

static const sfColor OVERLAY = {8, 10, 24, 190};
static const sfColor TITLE_COLOR = {255, 210, 90, 255};
static const sfColor LABEL = {200, 208, 235, 255};
static const sfColor FIELD_FILL = {20, 24, 44, 240};
static const sfColor STATUS = {120, 240, 130, 255};

sfFloatRect online_button_rect(online_button_t button)
{
    float top = BUTTONS_TOP + (float)button * (BUTTON_H + BUTTON_GAP);
    sfFloatRect rect = {(SCREEN_W - BUTTON_W) * 0.5f, top, BUTTON_W, BUTTON_H};

    if (button == ONLINE_BACK) {
        rect.top = FIELD_Y + FIELD_H + 44.0f; /* Below the address field. */
    }
    return rect;
}

int online_hovered(const game_t *game)
{
    for (int i = 0; i < ONLINE_BUTTON_COUNT; i++) {
        if (ui_contains(online_button_rect((online_button_t)i), game->mouse)) {
            return i;
        }
    }
    return UI_NO_WIDGET;
}

void online_click(game_t *game)
{
    switch (online_hovered(game)) {
    case ONLINE_HOST_COOP:
        net_host(game, NET_COOP);
        break;
    case ONLINE_HOST_VERSUS:
        net_host(game, NET_VERSUS);
        break;
    case ONLINE_JOIN:
        net_join(game);
        break;
    case ONLINE_BACK:
        net_close(game);
        game_open_screen(game, STATE_MENU);
        break;
    default:
        break;
    }
}

void online_type(game_t *game, unsigned character)
{
    char *address = game->net.address;
    size_t length = strlen(address);

    if (character == BACKSPACE) {
        if (length > 0) {
            address[length - 1] = '\0';
        }
        return;
    }
    if (character > 127 || length + 1 >= NET_ADDRESS_LENGTH) {
        return;
    }
    if (isalnum((int)character) || character == '.' || character == '-') {
        address[length] = (char)toupper((int)character);
        address[length + 1] = '\0';
    }
}

static void draw_centered(draw_t *draw, const char *text, float y, float scale,
                          sfColor color)
{
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, y),
              text_style(scale, color, TEXT_CENTER));
}

/* Editable address of the game to join, with a blinking cursor. */
static void draw_address(const game_t *game, draw_t *draw)
{
    sfFloatRect field = {(SCREEN_W - FIELD_W) * 0.5f, FIELD_Y, FIELD_W,
                         FIELD_H};
    bool cursor = sinf(game->time * CURSOR_RATE) > 0.0f;
    char text[ONLINE_BUFFER];

    snprintf(text, sizeof(text), "%s%s", game->net.address, cursor ? "_" : " ");
    draw_centered(draw, "ADDRESS OF THE GAME TO JOIN (TYPE TO EDIT)",
                  FIELD_Y - 26.0f, 2.0f, LABEL);
    ui_panel(draw, field, TITLE_COLOR, FIELD_FILL);
    draw_centered(draw, text, FIELD_Y + 12.0f, 3.0f, sfWhite);
}

void online_draw(const game_t *game, draw_t *draw)
{
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};
    int hovered = online_hovered(game);
    char text[ONLINE_BUFFER];

    draw_rect(draw, screen, OVERLAY);
    draw_centered(draw, "PLAY ONLINE", 60.0f, 8.0f, TITLE_COLOR);
    draw_centered(draw, "CO-OP: DEFEND ONE PATCH TOGETHER", 134.0f, 2.0f,
                  LABEL);
    draw_centered(draw, "VERSUS: YOUR KILLS RAID THE RIVAL - LAST PATCH WINS",
                  156.0f, 2.0f, LABEL);
    for (int i = 0; i < ONLINE_BUTTON_COUNT; i++) {
        ui_button(draw, online_button_rect((online_button_t)i),
                  BUTTON_LABELS[i], i == hovered);
    }
    draw_address(game, draw);
    draw_centered(draw, game->net.status, STATUS_Y, 2.5f, STATUS);
    snprintf(text, sizeof(text), "PORT %u - THE HOST MUST BE REACHABLE ON IT",
             (unsigned)game->net.port);
    draw_centered(draw, text, STATUS_Y + 34.0f, 2.0f, LABEL);
}
