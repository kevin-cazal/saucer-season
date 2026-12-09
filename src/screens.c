/*
 * screens.c - Full-screen overlays: pause and game over.
 */
#include "screens.h"

#include "game.h"
#include "text.h"

#include <math.h>
#include <stdio.h>

#define SCREEN_BUFFER 64
#define BLINK_RATE    4.0f
#define STAT_ROW_H    38.0f

#define RANK_Y 500.0f

static const sfColor OVERLAY = {8, 10, 24, 190};
static const sfColor TITLE_WARM = {255, 225, 90, 255};
static const sfColor LABEL = {190, 200, 230, 255};
static const sfColor DANGER = {255, 80, 80, 255};

static void draw_overlay(draw_t *draw)
{
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};

    draw_rect(draw, screen, OVERLAY);
}

static void draw_centered(draw_t *draw, const char *text, float y, float scale,
                          sfColor color)
{
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, y),
              text_style(scale, color, TEXT_CENTER));
}

void screens_draw_pause(draw_t *draw)
{
    draw_overlay(draw);
    draw_centered(draw, "PAUSED", 200.0f, 10.0f, sfWhite);
    draw_centered(draw, "CLICK OR PRESS P TO RESUME", 310.0f, 3.0f, LABEL);
    draw_centered(draw, "Q: QUIT TO TITLE", 346.0f, 3.0f, LABEL);
    draw_centered(
        draw, "MOUSE: AIM     LEFT CLICK: SHOOT     RIGHT CLICK / R: RELOAD",
        430.0f, 2.0f, LABEL);
    draw_centered(draw,
                  "SPACE: THUNDER     Q / WHEEL: SWAP WEAPON     M: MUTE     "
                  "F11: FULLSCREEN",
                  456.0f, 2.0f, LABEL);
    draw_centered(draw, "CONTROLLER: SEE OPTIONS TO CHOOSE THE BUTTONS", 482.0f,
                  2.0f, LABEL);
}

static void draw_stat(draw_t *draw, const char *label, int value, int row)
{
    float y = 310.0f + (float)row * STAT_ROW_H;
    char text[SCREEN_BUFFER];

    snprintf(text, sizeof(text), "%d", value);
    text_draw(draw, label, vec2(SCREEN_W * 0.5f - 20.0f, y),
              text_style(3.0f, LABEL, TEXT_RIGHT));
    text_draw(draw, text, vec2(SCREEN_W * 0.5f + 20.0f, y),
              text_style(3.0f, sfWhite, TEXT_LEFT));
}

/* Big title of the game-over screen. */
static const char *verdict(const game_t *game, sfColor *color)
{
    *color = DANGER;
    if (!net_is_versus(game)) {
        return (mode_info(game->mode)->time_limit > 0.0f) ? "TIME IS UP"
                                                          : "THE PATCH IS LOST";
    }
    switch (game->net.outcome) {
    case NET_VICTORY:
        *color = TITLE_WARM;
        return "VICTORY!";
    case NET_DRAW:
        *color = LABEL;
        return "DRAW";
    default:
        return "DEFEAT";
    }
}

/* What a click does from here. */
static const char *prompt(const game_t *game)
{
    if (!net_is_versus(game)) {
        return "CLICK TO TRY AGAIN";
    }
    if (game->net.ready) {
        return "WAITING FOR THE RIVAL...";
    }
    return game->net.rival.ready ? "RIVAL WANTS A REMATCH - CLICK!"
                                 : "CLICK FOR A REMATCH";
}

/* Where the run landed on the online leaderboard, when there is one. */
static void draw_rank(const game_t *game, draw_t *draw)
{
    if (game->board.status == BOARD_OFF || net_is_online(game)) {
        return;
    }
    if (game->board.rank > 0) {
        char text[SCREEN_BUFFER];

        snprintf(text, sizeof(text), "ONLINE RANK: %d", game->board.rank);
        draw_centered(draw, text, RANK_Y, 3.0f, TITLE_WARM);
    } else {
        draw_centered(draw, board_status_text(game), RANK_Y, 2.0f, LABEL);
    }
}

void screens_draw_game_over(const game_t *game, draw_t *draw)
{
    const player_t *player = &game->player;
    int accuracy = (player->shots > 0) ? player->hits * 100 / player->shots : 0;
    sfColor color = DANGER;
    const char *title = verdict(game, &color);

    draw_overlay(draw);
    draw_centered(draw, title, 110.0f, 9.0f, color);
    if (game->new_record) {
        draw_centered(draw, "NEW HIGH SCORE!", 210.0f, 5.0f, TITLE_WARM);
    }
    draw_centered(draw, mode_info(game->mode)->name, 272.0f, 2.5f, LABEL);
    draw_stat(draw, "SCORE", player->score, 0);
    draw_stat(draw, "WAVE REACHED", game->wave.number, 1);
    draw_stat(draw, "SAUCERS DESTROYED", player->kills, 2);
    draw_stat(draw, "ACCURACY %", accuracy, 3);
    draw_stat(draw, "BEST STREAK", player->best_combo, 4);
    draw_rank(game, draw);
    if (sinf(game->time * BLINK_RATE) > -0.3f) {
        draw_centered(draw, prompt(game), 546.0f, 5.0f, TITLE_WARM);
    }
    draw_centered(draw, "ESC: BACK TO TITLE", 610.0f, 2.0f, LABEL);
}
