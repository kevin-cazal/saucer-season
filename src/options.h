/*
 * options.h - Settings screen: volume, music, screen shake, fullscreen.
 */
#ifndef SS_OPTIONS_H
#define SS_OPTIONS_H

#include "draw.h"

typedef struct game game_t;

typedef enum {
    OPTION_VOLUME,
    OPTION_MUSIC,
    OPTION_SHAKE,
    OPTION_FULLSCREEN,
    OPTION_CONTROLLER, /* Opens the controller screen. */
    OPTION_BACK,
    OPTION_COUNT,
} option_t;

sfFloatRect options_row_rect(option_t option);

/* Row under the cursor, or UI_NO_WIDGET. */
int options_hovered(const game_t *game);

/* Changes the clicked setting, applies it and saves it. */
void options_click(game_t *game);
void options_draw(const game_t *game, draw_t *draw);

#endif /* SS_OPTIONS_H */
