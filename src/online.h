/*
 * online.h - Lobby screen: host or join a co-op or versus game.
 */
#ifndef SS_ONLINE_H
#define SS_ONLINE_H

#include "draw.h"

typedef struct game game_t;

typedef enum {
    ONLINE_HOST_COOP,
    ONLINE_HOST_VERSUS,
    ONLINE_JOIN,
    ONLINE_BACK,
    ONLINE_BUTTON_COUNT,
} online_button_t;

sfFloatRect online_button_rect(online_button_t button);

/* Button under the cursor, or UI_NO_WIDGET. */
int online_hovered(const game_t *game);

/* Handles a click at the current mouse position. */
void online_click(game_t *game);

/* Edits the address to join with a typed character (8 = backspace). */
void online_type(game_t *game, unsigned character);
void online_draw(const game_t *game, draw_t *draw);

#endif /* SS_ONLINE_H */
